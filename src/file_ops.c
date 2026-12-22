
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdint.h>

#include "file_ops.h"

/* Validate an octal permission or mask value. */
static int parse_octal(const char *text, long max, mode_t *mode)
{
    char *end;
    long value;

    if (text == NULL || *text == '\0')
        return 1;

    for (const char *p = text; *p != '\0'; p++)
    {
        if (*p < '0' || *p > '7')
            return 1;
    }

    errno = 0;
    value = strtol(text, &end, 8);

    if (errno != 0 || *end != '\0' ||
        value < 0 || value > max)
        return 1;

    *mode = (mode_t)value;
    return 0;
}

/* Create a hard link. */
int cmd_mylink(int argc, char **argv)
{
    if (argc != 3)
    {
        fprintf(stderr, "Usage: mylink source target\n");
        return 1;
    }

    if (link(argv[1], argv[2]) == -1)
    {
        perror("mylink");
        return 1;
    }

    return 0;
}

/* Create a symbolic link. */
int cmd_mysymlink(int argc, char **argv)
{
    if (argc != 3)
    {
        fprintf(stderr, "Usage: mysymlink target link_name\n");
        return 1;
    }

    if (symlink(argv[1], argv[2]) == -1)
    {
        perror("mysymlink");
        return 1;
    }

    return 0;
}

/* Read the target of a symbolic link. */
int cmd_myreadlink(int argc, char **argv)
{
    size_t capacity = 256;

    if (argc != 2)
    {
        fprintf(stderr, "Usage: myreadlink link_name\n");
        return 1;
    }

    while (1)
    {
        char *buffer = malloc(capacity);

        if (buffer == NULL)
        {
            perror("myreadlink: malloc");
            return 1;
        }

        ssize_t length = readlink(argv[1], buffer, capacity);

        if (length == -1)
        {
            perror("myreadlink");
            free(buffer);
            return 1;
        }

        if ((size_t)length < capacity)
        {
            int failed =
                fwrite(buffer, 1, (size_t)length, stdout)
                    != (size_t)length ||
                putchar('\n') == EOF;

            free(buffer);

            if (failed)
            {
                fprintf(stderr, "myreadlink: output error\n");
                return 1;
            }

            return 0;
        }

        free(buffer);

        if (capacity > SIZE_MAX / 2)
        {
            fprintf(stderr, "myreadlink: target too long\n");
            return 1;
        }

        capacity *= 2;
    }
}

/* Change file permissions. */
int cmd_mychmod(int argc, char **argv)
{
    mode_t mode;

    if (argc != 3)
    {
        fprintf(stderr, "Usage: mychmod mode file\n");
        return 1;
    }

    if (parse_octal(argv[1], 07777, &mode) != 0)
    {
        fprintf(stderr, "mychmod: invalid octal mode\n");
        return 1;
    }

    if (chmod(argv[2], mode) == -1)
    {
        perror("mychmod");
        return 1;
    }

    return 0;
}

/* Change the process file creation mask. */
int cmd_myumask(int argc, char **argv)
{
    mode_t mask;
    mode_t old_mask;

    if (argc != 2)
    {
        fprintf(stderr, "Usage: myumask mask\n");
        return 1;
    }

    if (parse_octal(argv[1], 0777, &mask) != 0)
    {
        fprintf(stderr, "myumask: invalid octal mask\n");
        return 1;
    }

    old_mask = umask(mask);

    if (printf("Old mask: %03o\nNew mask: %03o\n",
               (unsigned int)old_mask,
               (unsigned int)mask) < 0)
    {
        fprintf(stderr, "myumask: output error\n");
        return 1;
    }

    return 0;
}

/* Remove a file's directory entry. */
int cmd_myunlink(int argc, char **argv)
{
    if (argc != 2)
    {
        fprintf(stderr, "Usage: myunlink file\n");
        return 1;
    }

    if (unlink(argv[1]) == -1)
    {
        perror("myunlink");
        return 1;
    }

    return 0;
}
