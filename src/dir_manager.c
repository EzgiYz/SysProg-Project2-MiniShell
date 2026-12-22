#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <inttypes.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "dir_manager.h"

/* Join a directory path and an entry name. */
static char *join_path(const char *directory, const char *name)
{
    size_t dir_len = strlen(directory);
    size_t name_len = strlen(name);

    if (dir_len > SIZE_MAX - 2 ||
        name_len > SIZE_MAX - dir_len - 2) {
        errno = EOVERFLOW;
        return NULL;
    }

    size_t length = dir_len + name_len + 2;

    char *path = malloc(length);

    if (path == NULL) {
        return NULL;
    }

    snprintf(path, length, "%s%s%s",
             directory,
             dir_len > 0 && directory[dir_len - 1] == '/'
                 ? "" : "/",
             name);

    return path;
}

/* Compare directory entry names for sorting. */
static int compare_names(const void *a, const void *b)
{
    const char *const *first = a;
    const char *const *second = b;

    return strcmp(*first, *second);
}

/* Return the classification suffix of a file. */
static const char *file_suffix(const struct stat *info)
{
    if (S_ISLNK(info->st_mode)) {
        return "@";
    }

    if (S_ISDIR(info->st_mode)) {
        return "/";
    }

    if (S_ISREG(info->st_mode) &&
        (info->st_mode &
         (S_IXUSR | S_IXGRP | S_IXOTH))) {
        return "*";
    }

    return "";
}

int cmd_myls(int argc, char **argv)
{
    const char *directory = ".";

    if ((argc != 2 && argc != 3) ||
        strcmp(argv[1], "-F") != 0) {
        fprintf(stderr, "Usage: myls -F [directory]\n");
        return 1;
    }

    if (argc == 3) {
        directory = argv[2];
    }

    DIR *dir = opendir(directory);

    if (dir == NULL) {
        fprintf(stderr, "myls: %s: %s\n",
                directory, strerror(errno));
        return 1;
    }

    char **names = NULL;
    size_t count = 0;
    size_t capacity = 0;
    int status = 0;

    /* Collect directory entry names. */
    while (1) {
        errno = 0;
        struct dirent *entry = readdir(dir);

        if (entry == NULL) {
            if (errno != 0) {
                fprintf(stderr, "myls: readdir: %s\n",
                        strerror(errno));
                status = 1;
            }

            break;
        }

        if (strcmp(entry->d_name, ".") == 0 ||
            strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        if (count == capacity) {
            if (capacity > SIZE_MAX / sizeof(*names) / 2) {
                fprintf(stderr, "myls: too many entries\n");
                status = 1;
                break;
            }

            size_t new_capacity =
                capacity == 0 ? 16 : capacity * 2;

            char **temporary = realloc(
                names, new_capacity * sizeof(*names)
            );

            if (temporary == NULL) {
                fprintf(stderr, "myls: allocation failed\n");
                status = 1;
                break;
            }

            names = temporary;
            capacity = new_capacity;
        }

        names[count] = strdup(entry->d_name);

        if (names[count] == NULL) {
            fprintf(stderr, "myls: strdup failed\n");
            status = 1;
            break;
        }

        count++;
    }

    if (closedir(dir) != 0) {
        fprintf(stderr, "myls: closedir: %s\n",
                strerror(errno));
        status = 1;
    }

    /* Sort collected names alphabetically. */
    if (count > 1) {
        qsort(names, count, sizeof(*names), compare_names);
    }

    /* Read metadata and print classified names. */
    for (size_t i = 0; i < count; i++) {
        char *path = join_path(directory, names[i]);

        if (path == NULL) {
            fprintf(stderr, "myls: %s: %s\n",
                    names[i], strerror(errno));
            status = 1;
            continue;
        }

        struct stat info;

        if (lstat(path, &info) == -1) {
            fprintf(stderr, "myls: %s: %s\n",
                    path, strerror(errno));
            status = 1;
        } else {
            if (printf("%s%s\n", names[i],
                       file_suffix(&info)) < 0) {
                fprintf(stderr, "myls: output error\n");
                status = 1;
            }
        }

        free(path);
    }

    /* Release all allocated entry names. */
    for (size_t i = 0; i < count; i++) {
        free(names[i]);
    }

    free(names);

    return status;
}


/* Inode tracking hash set. */

typedef struct {
    dev_t device;
    ino_t inode;
    int occupied;
} InodeEntry;

typedef struct {
    InodeEntry *entries;
    size_t capacity;
    size_t count;
} InodeSet;

/* Mix device and inode values into a hash. */
static size_t inode_hash(dev_t device, ino_t inode)
{
    uint64_t hash = (uint64_t)device;

    hash ^= (uint64_t)inode +
            UINT64_C(0x9e3779b97f4a7c15) +
            (hash << 6) +
            (hash >> 2);

    hash ^= hash >> 30;
    hash *= UINT64_C(0xbf58476d1ce4e5b9);
    hash ^= hash >> 27;
    hash *= UINT64_C(0x94d049bb133111eb);
    hash ^= hash >> 31;

    return (size_t)hash;
}

/* Initialize an empty inode set. */
static int inode_set_init(InodeSet *set)
{
    set->capacity = 64;
    set->count = 0;

    set->entries = calloc(
        set->capacity,
        sizeof(*set->entries)
    );

    if (set->entries == NULL) {
        set->capacity = 0;
        return -1;
    }

    return 0;
}

/* Release all inode set resources. */
static void inode_set_destroy(InodeSet *set)
{
    free(set->entries);

    set->entries = NULL;
    set->capacity = 0;
    set->count = 0;
}

/* Expand the hash table and rehash existing entries. */
static int inode_set_grow(InodeSet *set)
{
    if (set->capacity >
        SIZE_MAX / sizeof(*set->entries) / 2) {
        errno = EOVERFLOW;
        return -1;
    }

    size_t new_capacity = set->capacity * 2;

    InodeEntry *new_entries = calloc(
        new_capacity,
        sizeof(*new_entries)
    );

    if (new_entries == NULL) {
        return -1;
    }

    for (size_t i = 0; i < set->capacity; i++) {
        InodeEntry entry = set->entries[i];

        if (!entry.occupied) {
            continue;
        }

        size_t index =
            inode_hash(entry.device, entry.inode)
            % new_capacity;

        while (new_entries[index].occupied) {
            index = (index + 1) % new_capacity;
        }

        new_entries[index] = entry;
    }

    free(set->entries);

    set->entries = new_entries;
    set->capacity = new_capacity;

    return 0;
}

/*
 * Return values:
 *  1: new inode inserted
 *  0: inode already exists
 * -1: allocation or capacity error
 */
static int inode_set_insert(
    InodeSet *set,
    dev_t device,
    ino_t inode
)
{
    size_t index =
        inode_hash(device, inode) % set->capacity;

    while (set->entries[index].occupied) {
        if (set->entries[index].device == device &&
            set->entries[index].inode == inode) {
            return 0;
        }

        index = (index + 1) % set->capacity;
    }

    /* Grow when the load factor reaches 75%. */
    if (set->count >=
        set->capacity - set->capacity / 4) {

        if (inode_set_grow(set) != 0) {
            return -1;
        }

        index =
            inode_hash(device, inode) % set->capacity;

        while (set->entries[index].occupied) {
            index = (index + 1) % set->capacity;
        }
    }

    set->entries[index].device = device;
    set->entries[index].inode = inode;
    set->entries[index].occupied = 1;

    set->count++;

    return 1;
}

/* Dynamic stack for directory traversal. */

typedef struct {
    char **items;
    size_t count;
    size_t capacity;
} PathStack;

static int path_stack_push(PathStack *stack, char *path)
{
    if (stack->count == stack->capacity) {
        if (stack->capacity >
            SIZE_MAX / sizeof(*stack->items) / 2) {
            errno = EOVERFLOW;
            return -1;
        }

        size_t new_capacity =
            stack->capacity == 0
                ? 16 : stack->capacity * 2;

        char **temporary = realloc(
            stack->items,
            new_capacity * sizeof(*stack->items)
        );

        if (temporary == NULL) {
            return -1;
        }

        stack->items = temporary;
        stack->capacity = new_capacity;
    }

    stack->items[stack->count++] = path;

    return 0;
}

static char *path_stack_pop(PathStack *stack)
{
    if (stack->count == 0) {
        return NULL;
    }

    return stack->items[--stack->count];
}

static void path_stack_destroy(PathStack *stack)
{
    for (size_t i = 0; i < stack->count; i++) {
        free(stack->items[i]);
    }

    free(stack->items);

    stack->items = NULL;
    stack->count = 0;
    stack->capacity = 0;
}

/* Directory traversal statistics. */

typedef struct {
    uintmax_t total_bytes;
    uintmax_t regular_files;
    uintmax_t directories;
    uintmax_t duplicate_files;
    uintmax_t skipped_symlinks;
    uintmax_t errors;
} DuStats;

static void du_error(
    DuStats *stats,
    const char *path,
    const char *message
)
{
    fprintf(stderr, "mydu: %s: %s\n", path, message);
    stats->errors++;
}

/* Analyze logical file sizes using iterative traversal. */

int cmd_mydu(int argc, char **argv)
{
    const char *directory = ".";
    int track_files = 1;

    /* Parse arguments. */

    if (argc == 2) {
        if (strcmp(argv[1], "-n") == 0) {
            track_files = 0;
        } else if (argv[1][0] != '-') {
            directory = argv[1];
        } else {
            fprintf(stderr,
                    "Usage: mydu [-n] [directory]\n");
            return 1;
        }
    } else if (argc == 3 &&
               strcmp(argv[1], "-n") == 0 &&
               argv[2][0] != '-') {
        track_files = 0;
        directory = argv[2];
    } else if (argc != 1) {
        fprintf(stderr,
                "Usage: mydu [-n] [directory]\n");
        return 1;
    }

    /* Validate the starting directory. */

    struct stat root_info;

    if (lstat(directory, &root_info) != 0) {
        fprintf(stderr, "mydu: %s: %s\n",
                directory, strerror(errno));
        return 1;
    }

    if (!S_ISDIR(root_info.st_mode)) {
        fprintf(stderr,
                "mydu: %s: not a directory\n",
                directory);
        return 1;
    }

    InodeSet files = {0};
    InodeSet visited_dirs = {0};
    PathStack stack = {0};
    DuStats stats = {0};

    /* Initialize inode tracking structures. */

    if (inode_set_init(&visited_dirs) != 0) {
        fprintf(stderr,
                "mydu: directory set allocation failed\n");
        return 1;
    }

    if (track_files &&
        inode_set_init(&files) != 0) {
        fprintf(stderr,
                "mydu: file set allocation failed\n");

        inode_set_destroy(&visited_dirs);
        return 1;
    }

    char *root_path = strdup(directory);

    if (root_path == NULL ||
        path_stack_push(&stack, root_path) != 0) {
        fprintf(stderr,
                "mydu: path allocation failed\n");

        free(root_path);
        inode_set_destroy(&files);
        inode_set_destroy(&visited_dirs);
        path_stack_destroy(&stack);

        return 1;
    }

    /* Process directories until the stack is empty. */

    while (stack.count > 0) {
        char *current = path_stack_pop(&stack);
        struct stat dir_info;

        if (lstat(current, &dir_info) != 0) {
            du_error(&stats, current, strerror(errno));
            free(current);
            continue;
        }

        if (!S_ISDIR(dir_info.st_mode)) {
            du_error(&stats, current, "not a directory");
            free(current);
            continue;
        }

        int visited = inode_set_insert(
            &visited_dirs,
            dir_info.st_dev,
            dir_info.st_ino
        );

        if (visited < 0) {
            du_error(&stats, current, strerror(errno));
            free(current);
            continue;
        }

        if (visited == 0) {
            free(current);
            continue;
        }

        DIR *dir = opendir(current);

        if (dir == NULL) {
            du_error(&stats, current, strerror(errno));
            free(current);
            continue;
        }

        stats.directories++;

        while (1) {
            errno = 0;

            struct dirent *entry = readdir(dir);

            if (entry == NULL) {
                if (errno != 0) {
                    du_error(
                        &stats,
                        current,
                        strerror(errno)
                    );
                }

                break;
            }

            if (strcmp(entry->d_name, ".") == 0 ||
                strcmp(entry->d_name, "..") == 0) {
                continue;
            }

            char *path = join_path(
                current,
                entry->d_name
            );

            if (path == NULL) {
                du_error(
                    &stats,
                    current,
                    strerror(errno)
                );
                continue;
            }

            struct stat info;

            if (lstat(path, &info) != 0) {
                du_error(&stats, path, strerror(errno));
                free(path);
                continue;
            }

            /* Never follow symbolic links. */

            if (S_ISLNK(info.st_mode)) {
                stats.skipped_symlinks++;
                free(path);
                continue;
            }

            /* Schedule subdirectories for traversal. */

            if (S_ISDIR(info.st_mode)) {
                if (path_stack_push(&stack, path) != 0) {
                    du_error(
                        &stats,
                        path,
                        strerror(errno)
                    );
                    free(path);
                }

                continue;
            }

            /* Ignore non-regular files. */

            if (!S_ISREG(info.st_mode)) {
                free(path);
                continue;
            }

            stats.regular_files++;

            /* Deduplicate regular files by device and inode. */

            if (track_files) {
                int inserted = inode_set_insert(
                    &files,
                    info.st_dev,
                    info.st_ino
                );

                if (inserted < 0) {
                    du_error(
                        &stats,
                        path,
                        strerror(errno)
                    );

                    free(path);
                    continue;
                }

                if (inserted == 0) {
                    stats.duplicate_files++;
                    free(path);
                    continue;
                }
            }

            /* Check logical size and integer overflow. */

            if (info.st_size < 0 ||
                (uintmax_t)info.st_size >
                    UINTMAX_MAX - stats.total_bytes) {

                du_error(&stats, path, "size overflow");
                free(path);
                continue;
            }

            stats.total_bytes +=
                (uintmax_t)info.st_size;

            free(path);
        }

        if (closedir(dir) != 0) {
            du_error(&stats, current, strerror(errno));
        }

        free(current);
    }

    /* Release traversal resources. */

    path_stack_destroy(&stack);
    inode_set_destroy(&files);
    inode_set_destroy(&visited_dirs);

    /* Display results and experiment statistics. */

    int output_status = printf(
        "Directory: %s\n"
        "Inode tracking: %s\n"
        "Total bytes: %" PRIuMAX "\n"
        "Total KiB: %.2Lf\n"
        "Total MiB: %.2Lf\n"
        "Regular files: %" PRIuMAX "\n"
        "Directories: %" PRIuMAX "\n"
        "Duplicate files skipped: %" PRIuMAX "\n"
        "Symbolic links skipped: %" PRIuMAX "\n"
        "Errors: %" PRIuMAX "\n",
        directory,
        track_files ? "enabled" : "disabled",
        stats.total_bytes,
        (long double)stats.total_bytes / 1024.0L,
        (long double)stats.total_bytes /
            (1024.0L * 1024.0L),
        stats.regular_files,
        stats.directories,
        stats.duplicate_files,
        stats.skipped_symlinks,
        stats.errors
    );

    if (output_status < 0) {
        fprintf(stderr, "mydu: output error\n");
        return 1;
    }

    return stats.errors == 0 ? 0 : 1;
}
