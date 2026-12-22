#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "benchmark.h"
#include "dir_manager.h"
#include "file_ops.h"
#include "shell.h"

typedef int (*BuiltinFunc)(int argc, char **argv);

typedef struct {
    const char *name;
    BuiltinFunc func;
} BuiltinEntry;

typedef struct {
    int orig_fd;
    int saved_fd;
} SavedFd;

static const BuiltinEntry BUILTINS[] = {
    { "myls",        cmd_myls        },
    { "mydu",        cmd_mydu        },
    { "mylink",      cmd_mylink      },
    { "mysymlink",   cmd_mysymlink   },
    { "myreadlink",  cmd_myreadlink  },
    { "mychmod",     cmd_mychmod     },
    { "myunlink",    cmd_myunlink    },
    { "mycat_bench", cmd_mycat_bench }
};

static BuiltinFunc find_child_builtin(const char *name)
{
    size_t count = sizeof(BUILTINS) / sizeof(BUILTINS[0]);
    for (size_t i = 0; i < count; ++i) {
        if (strcmp(name, BUILTINS[i].name) == 0) {
            return BUILTINS[i].func;
        }
    }
    return NULL;
}

static int is_valid_fd_number(long fd)
{
    long max_fd = sysconf(_SC_OPEN_MAX);
    if (max_fd <= 0) {
        max_fd = 1024;
    }
    return (fd >= 0 && fd < max_fd && fd <= INT_MAX);
}

/* Keep one extra slot for the NULL terminator required by execvp. */
static int append_arg(Command *command, char *arg)
{
    char **new_argv = realloc(
        command->argv,
        (command->argc + 2) * sizeof(char *)
    );
    if (new_argv == NULL) {
        perror("realloc");
        free(arg);
        return -1;
    }

    command->argv = new_argv;
    command->argv[command->argc] = arg;
    command->argc++;
    command->argv[command->argc] = NULL;
    return 0;
}

static int append_redirection(
    Command *command,
    RedirectionType type,
    int target_fd,
    int source_fd,
    char *path)
{
    Redirection *new_redirs = realloc(
        command->redirections,
        (command->redirection_count + 1) * sizeof(Redirection)
    );
    if (new_redirs == NULL) {
        perror("realloc");
        free(path);
        return -1;
    }

    command->redirections = new_redirs;
    command->redirections[command->redirection_count].type = type;
    command->redirections[command->redirection_count].target_fd = target_fd;
    command->redirections[command->redirection_count].source_fd = source_fd;
    command->redirections[command->redirection_count].path = path;
    command->redirection_count++;
    return 0;
}

static int parse_fd_digits(const char *start, size_t len, int *out_fd)
{
    if (len == 0 || len > 18) {
        return -1;
    }

    char buf[20];
    memcpy(buf, start, len);
    buf[len] = '\0';

    errno = 0;
    char *endptr = NULL;
    long val = strtol(buf, &endptr, 10);
    if (errno != 0 || endptr != buf + len || !is_valid_fd_number(val)) {
        return -1;
    }

    *out_fd = (int)val;
    return 0;
}

/* Inside quotes, whitespace and redirection symbols are literal characters. */
static int read_word_token(const char *line, size_t *pos, char **out_word)
{
    size_t cap = 32;
    size_t len = 0;
    char *buf = malloc(cap);
    if (buf == NULL) {
        perror("malloc");
        return -1;
    }

    char quote = '\0';
    size_t i = *pos;

    while (line[i] != '\0') {
        char c = line[i];

        if (quote != '\0') {
            if (c == quote) {
                quote = '\0';
                i++;
                continue;
            }
        } else {
            if (c == '\'' || c == '"') {
                quote = c;
                i++;
                continue;
            }
            if (isspace((unsigned char)c) || c == '<' || c == '>') {
                break;
            }
        }

        if (len + 2 > cap) {
            size_t new_cap = cap * 2;
            char *tmp = realloc(buf, new_cap);
            if (tmp == NULL) {
                perror("realloc");
                free(buf);
                return -1;
            }
            buf = tmp;
            cap = new_cap;
        }

        buf[len++] = c;
        i++;
    }

    if (quote != '\0') {
        fprintf(stderr, "Syntax error: unclosed quote.\n");
        free(buf);
        return -1;
    }

    buf[len] = '\0';
    *pos = i;
    *out_word = buf;
    return 0;
}

static int fd_already_saved(const SavedFd *saved, size_t count, int fd)
{
    for (size_t i = 0; i < count; ++i) {
        if (saved[i].orig_fd == fd) {
            return 1;
        }
    }
    return 0;
}

/* A negative saved descriptor means the original slot must be closed again. */
static void restore_parent_fds(SavedFd *saved, size_t count)
{
    for (size_t i = count; i > 0; --i) {
        int orig = saved[i - 1].orig_fd;
        int copy = saved[i - 1].saved_fd;
        if (copy >= 0) {
            if (dup2(copy, orig) < 0) {
                perror("dup2 restore");
            }
            if (close(copy) < 0) {
                perror("close restore");
            }
        } else {
            close(orig);
        }
    }
    free(saved);
}

/* A buffered write can fail only at flush time. Check both streams
 * before restoring descriptors or leaving the child via _exit(). */
static int flush_outputs(void)
{
    int failed = 0;
    int result = fflush(stdout);
    if (result == EOF || ferror(stdout)) {
        if (result != EOF) {
            errno = EIO;
        }
        perror("stdout");
        clearerr(stdout);
        failed = 1;
    }
    if (fflush(stderr) == EOF || ferror(stderr)) {
        clearerr(stderr);
        failed = 1;
    }
    return failed;
}

static int execute_parent_myumask(const Command *command)
{
    SavedFd *saved = NULL;
    size_t saved_count = 0;

    if (command->redirection_count > 0) {
        /* Keep backup descriptors outside all source and target slots in this command. */
        int min_save_fd = STDERR_FILENO + 1;
        for (size_t i = 0; i < command->redirection_count; ++i) {
            if (command->redirections[i].target_fd >= min_save_fd) {
                min_save_fd = command->redirections[i].target_fd + 1;
            }
            if (command->redirections[i].type == REDIR_DUP_FD &&
                command->redirections[i].source_fd >= min_save_fd) {
                min_save_fd = command->redirections[i].source_fd + 1;
            }
        }

        saved = malloc(command->redirection_count * sizeof(SavedFd));
        if (saved == NULL) {
            perror("malloc");
            return 1;
        }

        for (size_t i = 0; i < command->redirection_count; ++i) {
            int tfd = command->redirections[i].target_fd;
            /* Repeated redirects must restore the original descriptor, not an intermediate one. */
            if (fd_already_saved(saved, saved_count, tfd)) {
                continue;
            }

            int dup_fd = -1;
            if (fcntl(tfd, F_GETFD) >= 0) {
                dup_fd = fcntl(tfd, F_DUPFD_CLOEXEC, min_save_fd);
                if (dup_fd < 0) {
                    perror("fcntl");
                    restore_parent_fds(saved, saved_count);
                    return 1;
                }
            }

            saved[saved_count].orig_fd = tfd;
            saved[saved_count].saved_fd = dup_fd;
            saved_count++;
        }

        if (flush_outputs() != 0) {
            restore_parent_fds(saved, saved_count);
            return 1;
        }

        if (redirection_apply(command->redirections, command->redirection_count) != 0) {
            (void)flush_outputs();
            restore_parent_fds(saved, saved_count);
            return 1;
        }
    }

    int status = cmd_myumask((int)command->argc, command->argv);

    if (flush_outputs() != 0) {
        status = 1;
    }
    if (saved != NULL) {
        restore_parent_fds(saved, saved_count);
    }

    return status;
}

int shell_parse(const char *line, Command *command)
{
    if (command == NULL) {
        return 1;
    }
    *command = (Command){0};

    if (line == NULL) {
        return 0;
    }

    size_t i = 0;
    while (line[i] != '\0') {
        while (line[i] != '\0' && isspace((unsigned char)line[i])) {
            i++;
        }
        if (line[i] == '\0') {
            break;
        }

        /* Only digits adjacent to an operator specify a descriptor. In 2 >f, 2 is an argument. */
        size_t digit_start = i;
        size_t j = i;
        while (isdigit((unsigned char)line[j])) {
            j++;
        }
        int has_explicit_fd = (j > digit_start && (line[j] == '<' || line[j] == '>'));

        if (has_explicit_fd || line[i] == '<' || line[i] == '>') {
            int explicit_fd = -1;
            if (has_explicit_fd) {
                if (parse_fd_digits(&line[digit_start], j - digit_start, &explicit_fd) < 0) {
                    fprintf(stderr, "Syntax error: invalid file descriptor.\n");
                    shell_free_command(command);
                    return 1;
                }
                i = j;
            }

            if (line[i] == '<') {
                int target_fd = has_explicit_fd ? explicit_fd : STDIN_FILENO;
                i++;

                while (line[i] != '\0' && isspace((unsigned char)line[i])) {
                    i++;
                }
                if (line[i] == '\0' || line[i] == '<' || line[i] == '>') {
                    fprintf(stderr, "Syntax error: missing redirection target.\n");
                    shell_free_command(command);
                    return 1;
                }

                char *target_path = NULL;
                if (read_word_token(line, &i, &target_path) < 0) {
                    shell_free_command(command);
                    return 1;
                }
                if (append_redirection(command, REDIR_INPUT, target_fd, -1, target_path) < 0) {
                    shell_free_command(command);
                    return 1;
                }
            } else {
                int target_fd = has_explicit_fd ? explicit_fd : STDOUT_FILENO;
                i++;

                if (line[i] == '&') {
                    i++;
                    size_t src_start = i;
                    while (isdigit((unsigned char)line[i])) {
                        i++;
                    }
                    int source_fd = -1;
                    if (i == src_start ||
                        parse_fd_digits(&line[src_start], i - src_start, &source_fd) < 0 ||
                        (line[i] != '\0' && !isspace((unsigned char)line[i]) &&
                         line[i] != '<' && line[i] != '>')) {
                        fprintf(stderr, "Syntax error: invalid file descriptor after '>&'.\n");
                        shell_free_command(command);
                        return 1;
                    }
                    if (append_redirection(command, REDIR_DUP_FD, target_fd, source_fd, NULL) < 0) {
                        shell_free_command(command);
                        return 1;
                    }
                } else {
                    RedirectionType type = REDIR_OUTPUT;
                    if (line[i] == '>') {
                        type = REDIR_APPEND;
                        i++;
                    }

                    while (line[i] != '\0' && isspace((unsigned char)line[i])) {
                        i++;
                    }
                    if (line[i] == '\0' || line[i] == '<' || line[i] == '>') {
                        fprintf(stderr, "Syntax error: missing redirection target.\n");
                        shell_free_command(command);
                        return 1;
                    }

                    char *target_path = NULL;
                    if (read_word_token(line, &i, &target_path) < 0) {
                        shell_free_command(command);
                        return 1;
                    }
                    if (append_redirection(command, type, target_fd, -1, target_path) < 0) {
                        shell_free_command(command);
                        return 1;
                    }
                }
            }
        } else {
            char *word = NULL;
            if (read_word_token(line, &i, &word) < 0) {
                shell_free_command(command);
                return 1;
            }
            if (append_arg(command, word) < 0) {
                shell_free_command(command);
                return 1;
            }
        }
    }

    if (command->argc == 0 && command->redirection_count > 0) {
        fprintf(stderr, "Syntax error: missing command.\n");
        shell_free_command(command);
        return 1;
    }

    return 0;
}

/* A successful exec replaces the child image. All other paths return
 * here so the child can release its private copy of the shell input. */
static int run_child(const Command *command, BuiltinFunc builtin)
{
    if (redirection_apply(command->redirections, command->redirection_count) != 0) {
        return 1;
    }

    if (builtin != NULL) {
        int rc = builtin((int)command->argc, command->argv);
        return (rc >= 0 && rc <= 255) ? rc : 1;
    }

    execvp(command->argv[0], command->argv);
    int saved_errno = errno;
    perror(command->argv[0]);
    return saved_errno == ENOENT ? 127 : 126;
}

/* Only shell_run owns both the getline buffer and a parser-built command. */
static int execute_command(const Command *command, char *owned_line)
{
    if (command == NULL || command->argc == 0 || command->argv == NULL) {
        return 0;
    }

    if (command->argc > (size_t)INT_MAX) {
        fprintf(stderr, "Error: too many arguments.\n");
        return 1;
    }

    if (strcmp(command->argv[0], "myumask") == 0) {
        return execute_parent_myumask(command);
    }

    BuiltinFunc builtin = find_child_builtin(command->argv[0]);

    /* Flush before forking so buffered parent output is not emitted twice. */
    if (flush_outputs() != 0) {
        return 1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        int rc = run_child(command, builtin);
        if (flush_outputs() != 0 && rc == 0) {
            rc = 1;
        }

        /* After fork, releasing the child copy cannot change the parent command. */
        if (owned_line != NULL) {
            Command child_command = *command;
            shell_free_command(&child_command);
            free(owned_line);
        }
        _exit(rc);
    }

    int status = 0;
    /* Retry on signal interruption so the next prompt waits for this child. */
    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR) {
            continue;
        }
        perror("waitpid");
        return 1;
    }

    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        return 128 + WTERMSIG(status);
    }
    return 1;
}

int shell_execute(const Command *command)
{
    /* Callers may supply borrowed or stack-backed arguments. */
    return execute_command(command, NULL);
}

int shell_run(void)
{
    char *line = NULL;
    size_t capacity = 0;
    int interactive = isatty(STDIN_FILENO);

    while (1) {
        if (interactive) {
            fputs("minishell> ", stdout);
            fflush(stdout);
        }

        ssize_t nread = getline(&line, &capacity, stdin);
        if (nread < 0) {
            if (ferror(stdin)) {
                perror("getline");
                free(line);
                return 1;
            }
            if (interactive) {
                fputc('\n', stdout);
                fflush(stdout);
            }
            break;
        }

        if (nread > 0 && line[nread - 1] == '\n') {
            line[nread - 1] = '\0';
        }

        Command command;
        if (shell_parse(line, &command) != 0) {
            continue;
        }

        if (command.argc == 0) {
            shell_free_command(&command);
            continue;
        }

        if (strcmp(command.argv[0], "exit") == 0) {
            shell_free_command(&command);
            break;
        }

        (void)execute_command(&command, line);
        shell_free_command(&command);
    }

    free(line);
    return 0;
}

void shell_free_command(Command *command)
{
    if (command == NULL) {
        return;
    }

    for (size_t i = 0; i < command->argc; ++i) {
        free(command->argv[i]);
    }

    for (size_t i = 0; i < command->redirection_count; ++i) {
        free(command->redirections[i].path);
    }

    free(command->argv);
    free(command->redirections);

    *command = (Command){0};
}
