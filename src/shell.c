#include <stdio.h>
#include <stdlib.h>

#include "shell.h"

int shell_run(void)
{
    puts("MiniShell - System Programming Project 2");
    puts("Project foundation initialized.");
    return 0;
}

int shell_parse(const char *line, Command *command)
{
    (void)line;

    if (command != NULL) {
        *command = (Command){0};
    }

    /* TODO(Ezgi): Implement command parsing. */
    return 1;
}

int shell_execute(const Command *command)
{
    (void)command;

    /* TODO(Ezgi): Implement command execution. */
    return 1;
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
