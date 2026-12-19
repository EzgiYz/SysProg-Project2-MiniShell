
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>

#include "benchmark.h"

/* Write all bytes, including handling short writes. */
static int write_all(int fd, const void *buffer, size_t size)
{
    const unsigned char *data = buffer;
    size_t offset = 0;

    while (offset < size)
    {
        ssize_t written = write(
            fd, data + offset, size - offset
        );

        if (written < 0 && errno == EINTR)
            continue;

        if (written <= 0)
        {
            if (written == 0)
                errno = EIO;

            perror("benchmark: write");
            return 1;
        }

        offset += (size_t)written;
    }

    return 0;
}

/* Methods A and B: POSIX read/write. */
static int copy_syscall(int source_fd, int target_fd,
                        size_t buffer_size)
{
    unsigned char *buffer = malloc(buffer_size);
    int result = 0;

    if (buffer == NULL)
    {
        perror("benchmark: malloc");
        return 1;
    }

    while (1)
    {
        ssize_t count = read(
            source_fd, buffer, buffer_size
        );

        if (count < 0 && errno == EINTR)
            continue;

        if (count < 0)
        {
            perror("benchmark: read");
            result = 1;
            break;
        }

        if (count == 0)
            break;

        if (write_all(target_fd, buffer,
                      (size_t)count) != 0)
        {
            result = 1;
            break;
        }
    }

    free(buffer);
    return result;
}

/* Method C: character-based standard I/O. */
static int copy_stdio_char(FILE *source, FILE *target)
{
    int character;

    while ((character = fgetc(source)) != EOF)
    {
        if (fputc(character, target) == EOF)
        {
            perror("benchmark: fputc");
            return 1;
        }
    }

    if (ferror(source))
    {
        perror("benchmark: fgetc");
        return 1;
    }

    return 0;
}

/* Method D: buffered standard I/O. */
static int copy_stdio_buffered(FILE *source,
                               FILE *target,
                               size_t buffer_size)
{
    unsigned char *buffer = malloc(buffer_size);
    int result = 0;

    if (buffer == NULL)
    {
        perror("benchmark: malloc");
        return 1;
    }

    while (1)
    {
        size_t count = fread(
            buffer, 1, buffer_size, source
        );

        if (count > 0)
        {
            if (fwrite(buffer, 1, count, target)
                != count)
            {
                perror("benchmark: fwrite");
                result = 1;
                break;
            }
        }

        if (count < buffer_size)
        {
            if (ferror(source))
            {
                perror("benchmark: fread");
                result = 1;
            }
            else if (!feof(source))
            {
                fprintf(stderr,
                        "benchmark: unexpected short read\n");
                result = 1;
            }

            break;
        }
    }

    free(buffer);
    return result;
}

/* Validate supported benchmark buffer sizes. */
static int valid_buffer(size_t size)
{
    return size == 128 ||
           size == 1024 ||
           size == 8192 ||
           size == 65536;
}

/* Copy a file using the selected benchmark method. */
int benchmark_copy(
    const char *source,
    const char *target,
    BenchmarkMethod method,
    size_t buffer_size
)
{
    int source_fd = -1;
    int target_fd = -1;
    int result = 1;

    FILE *source_stream = NULL;
    FILE *target_stream = NULL;

    struct stat source_info;
    struct stat target_info;

    /* Validate the method and buffer size. */
    switch (method)
    {
        case BENCH_SYSCALL_BYTE:
        case BENCH_STDIO_CHAR:
            if (buffer_size != 1)
                goto invalid_buffer;
            break;

        case BENCH_SYSCALL_BUFFERED:
        case BENCH_STDIO_BUFFERED:
            if (!valid_buffer(buffer_size))
                goto invalid_buffer;
            break;

        default:
            fprintf(stderr, "benchmark: invalid method\n");
            return 1;
    }

    source_fd = open(source, O_RDONLY);

    if (source_fd == -1)
    {
        perror("benchmark: open source");
        goto cleanup;
    }

    if (fstat(source_fd, &source_info) == -1)
    {
        perror("benchmark: fstat source");
        goto cleanup;
    }

    if (!S_ISREG(source_info.st_mode))
    {
        fprintf(stderr,
                "benchmark: source must be a regular file\n");
        goto cleanup;
    }

    /*
     * Open without O_TRUNC to avoid destroying the
     * source if the target refers to the same inode.
     */
    target_fd = open(target, O_WRONLY | O_CREAT, 0666);

    if (target_fd == -1)
    {
        perror("benchmark: open target");
        goto cleanup;
    }

    if (fstat(target_fd, &target_info) == -1)
    {
        perror("benchmark: fstat target");
        goto cleanup;
    }

    if (source_info.st_dev == target_info.st_dev &&
        source_info.st_ino == target_info.st_ino)
    {
        fprintf(stderr,
                "benchmark: source and target are the same file\n");
        goto cleanup;
    }

    if (!S_ISREG(target_info.st_mode))
    {
        fprintf(stderr,
                "benchmark: target must be a regular file\n");
        goto cleanup;
    }

    /* Truncate only after the inode safety check. */
    if (ftruncate(target_fd, 0) == -1)
    {
        perror("benchmark: ftruncate");
        goto cleanup;
    }

    if (method == BENCH_SYSCALL_BYTE ||
        method == BENCH_SYSCALL_BUFFERED)
    {
        result = copy_syscall(
            source_fd, target_fd, buffer_size
        );
    }
    else
    {
        source_stream = fdopen(source_fd, "rb");

        if (source_stream == NULL)
        {
            perror("benchmark: fdopen source");
            goto cleanup;
        }

        /* The stream now owns this descriptor. */
        source_fd = -1;

        target_stream = fdopen(target_fd, "wb");

        if (target_stream == NULL)
        {
            perror("benchmark: fdopen target");
            goto cleanup;
        }

        target_fd = -1;

        if (method == BENCH_STDIO_CHAR)
        {
            result = copy_stdio_char(
                source_stream, target_stream
            );
        }
        else
        {
            result = copy_stdio_buffered(
                source_stream, target_stream, buffer_size
            );
        }

        if (fflush(target_stream) == EOF)
        {
            perror("benchmark: fflush");
            result = 1;
        }
    }

cleanup:

    if (target_stream != NULL)
    {
        if (fclose(target_stream) == EOF)
        {
            perror("benchmark: fclose target");
            result = 1;
        }
    }

    if (source_stream != NULL)
    {
        if (fclose(source_stream) == EOF)
        {
            perror("benchmark: fclose source");
            result = 1;
        }
    }

    if (target_fd != -1 && close(target_fd) == -1)
    {
        perror("benchmark: close target");
        result = 1;
    }

    if (source_fd != -1 && close(source_fd) == -1)
    {
        perror("benchmark: close source");
        result = 1;
    }

    return result;

invalid_buffer:

    fprintf(stderr, "benchmark: invalid buffer size\n");
    return 1;
}

/* Parse and execute the benchmark command. */
int cmd_mycat_bench(int argc, char **argv)
{
    BenchmarkMethod method;
    char *end;
    unsigned long size;

    if (argc != 5)
    {
        fprintf(stderr,
                "Usage: mycat_bench source target method buffer\n");
        fprintf(stderr, "Methods: A, B, C, D\n");
        return 1;
    }

    if (strcmp(argv[3], "A") == 0)
        method = BENCH_SYSCALL_BYTE;
    else if (strcmp(argv[3], "B") == 0)
        method = BENCH_SYSCALL_BUFFERED;
    else if (strcmp(argv[3], "C") == 0)
        method = BENCH_STDIO_CHAR;
    else if (strcmp(argv[3], "D") == 0)
        method = BENCH_STDIO_BUFFERED;
    else
    {
        fprintf(stderr, "mycat_bench: invalid method\n");
        return 1;
    }

    if (argv[4][0] == '\0')
    {
        fprintf(stderr, "mycat_bench: invalid buffer\n");
        return 1;
    }

    for (const char *p = argv[4]; *p != '\0'; p++)
    {
        if (*p < '0' || *p > '9')
        {
            fprintf(stderr, "mycat_bench: invalid buffer\n");
            return 1;
        }
    }

    errno = 0;
    size = strtoul(argv[4], &end, 10);

    if (errno != 0 || *end != '\0' ||
        size == 0 || size > 65536)
    {
        fprintf(stderr, "mycat_bench: invalid buffer\n");
        return 1;
    }

    return benchmark_copy(
        argv[1], argv[2], method, (size_t)size
    );
}
