
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

int main(void)
{
    char path[] = "/tmp/minishell_unlink_XXXXXX";
    const char data[] = "File is still accessible!";
    char buffer[sizeof(data)] = {0};

    struct stat info;
    int result = 1;

    /* Create and open a temporary file. */
    int fd = mkstemp(path);

    if (fd == -1)
    {
        perror("mkstemp");
        return 1;
    }

    printf("File created: %s\n", path);
    printf("File descriptor: %d\n", fd);

    /* Write test data to the file. */
    size_t offset = 0;

    while (offset < strlen(data))
    {
        ssize_t written = write(
            fd, data + offset, strlen(data) - offset
        );

        if (written == -1 && errno == EINTR)
            continue;

        if (written <= 0)
        {
            fprintf(stderr, "Write failed\n");
            goto cleanup;
        }

        offset += (size_t)written;
    }

    /* Check the initial link count. */
    if (fstat(fd, &info) == -1)
    {
        perror("fstat");
        goto cleanup;
    }

    printf("Link count before unlink: %lu\n",
           (unsigned long)info.st_nlink);

    if (info.st_nlink != 1)
        goto cleanup;

    /* Remove the file's directory entry. */
    if (unlink(path) == -1)
    {
        perror("unlink");
        goto cleanup;
    }

    printf("unlink() successful.\n");

    /* Verify that the pathname no longer exists. */
    if (lstat(path, &info) != -1 || errno != ENOENT)
    {
        fprintf(stderr, "FAIL: pathname still exists\n");
        goto cleanup;
    }

    printf("PASS: pathname no longer exists.\n");

    /* Inspect the file through its open descriptor. */
    if (fstat(fd, &info) == -1)
    {
        perror("fstat");
        goto cleanup;
    }

    printf("Link count after unlink: %lu\n",
           (unsigned long)info.st_nlink);

    if (info.st_nlink != 0)
        goto cleanup;

    /* Return to the beginning of the file. */
    if (lseek(fd, 0, SEEK_SET) == -1)
    {
        perror("lseek");
        goto cleanup;
    }

    /* Read the data using the open descriptor. */
    offset = 0;

    while (offset < strlen(data))
    {
        ssize_t bytes_read = read(
            fd, buffer + offset, strlen(data) - offset
        );

        if (bytes_read == -1 && errno == EINTR)
            continue;

        if (bytes_read <= 0)
        {
            fprintf(stderr, "Read failed\n");
            goto cleanup;
        }

        offset += (size_t)bytes_read;
    }

    printf("Data read after unlink: %s\n", buffer);

    if (memcmp(data, buffer, strlen(data)) != 0)
    {
        fprintf(stderr, "FAIL: content mismatch\n");
        goto cleanup;
    }

    printf("PASS: file content is still accessible.\n");
    result = 0;

cleanup:

    if (close(fd) == -1)
    {
        perror("close");
        result = 1;
    }
    else
    {
        printf("File descriptor closed.\n");
    }

    if (unlink(path) == -1 && errno != ENOENT)
    {
        perror("cleanup unlink");
        result = 1;
    }

    if (result == 0)
        printf("PASS: Open FD unlink test completed.\n");
    else
        fprintf(stderr, "FAIL: Open FD unlink test.\n");

    return result;
}
