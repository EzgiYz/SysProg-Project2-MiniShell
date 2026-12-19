
#include <stdio.h>
#include <string.h>

#include "file_ops.h"

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "Usage: file_ops_driver command [args]\n");
        return 1;
    }

    argc--;
    argv++;

    if (strcmp(argv[0], "mylink") == 0)
        return cmd_mylink(argc, argv);

    if (strcmp(argv[0], "mysymlink") == 0)
        return cmd_mysymlink(argc, argv);

    if (strcmp(argv[0], "myreadlink") == 0)
        return cmd_myreadlink(argc, argv);

    if (strcmp(argv[0], "mychmod") == 0)
        return cmd_mychmod(argc, argv);

    if (strcmp(argv[0], "myumask") == 0)
        return cmd_myumask(argc, argv);

    if (strcmp(argv[0], "myunlink") == 0)
        return cmd_myunlink(argc, argv);

    fprintf(stderr, "Unknown command: %s\n", argv[0]);
    return 1;
}
