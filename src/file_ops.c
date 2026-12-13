#include <stdio.h>

#include "file_ops.h"

static int not_implemented(const char *command)
{
    fprintf(stderr, "%s not implemented.\n", command);
    return 1;
}

int cmd_mylink(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return not_implemented("mylink");
}

int cmd_mysymlink(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return not_implemented("mysymlink");
}

int cmd_myreadlink(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return not_implemented("myreadlink");
}

int cmd_mychmod(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return not_implemented("mychmod");
}

int cmd_myumask(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return not_implemented("myumask");
}

int cmd_myunlink(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return not_implemented("myunlink");
}
