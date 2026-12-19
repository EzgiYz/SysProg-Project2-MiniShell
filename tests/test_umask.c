
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

#include "file_ops.h"

int main(void)
{
    char directory[] = "/tmp/minishell_umask_XXXXXX";
    char path[256];
    char *args[] = {"myumask", "027", NULL};

    struct stat info;
    int result = 1;

    /* Save the original process mask. */
    mode_t old_mask = umask(0);
    umask(old_mask);

    /* Create an isolated temporary directory. */
    if (mkdtemp(directory) == NULL)
    {
        perror("mkdtemp");
        return 1;
    }

    snprintf(path, sizeof(path), "%s/test.txt", directory);

    /* Execute the built-in command in this process. */
    if (cmd_myumask(2, args) != 0)
        goto cleanup;

    /* Create a file with requested permissions 0666. */
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);

    if (fd == -1)
    {
        perror("open");
        goto cleanup;
    }

    if (close(fd) == -1)
    {
        perror("close");
        goto cleanup;
    }

    /* Check the actual file permissions. */
    if (stat(path, &info) == -1)
    {
        perror("stat");
        goto cleanup;
    }

    mode_t actual = info.st_mode & 0777;

    printf("Requested permissions: 0666\n");
    printf("Applied umask: 0027\n");
    printf("Expected permissions: 0640\n");
    printf("Actual permissions: %04o\n",
           (unsigned int)actual);

    if (actual == 0640)
    {
        printf("PASS: Umask persistence test.\n");
        result = 0;
    }
    else
    {
        fprintf(stderr, "FAIL: Incorrect permissions.\n");
    }

cleanup:

    /* Restore the original mask and remove test files. */
    umask(old_mask);

    unlink(path);
    rmdir(directory);

    return result;
}
