#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>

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

int cmd_mydu(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    /* TODO(Serra): Implement directory analysis. */

    fprintf(stderr, "mydu not implemented.\n");
    return 1;
}
