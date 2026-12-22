#ifndef BENCHMARK_H
#define BENCHMARK_H

#include <stddef.h>

/* A and B use file descriptors. C and D use buffered C streams. */
typedef enum {
    BENCH_SYSCALL_BYTE,
    BENCH_SYSCALL_BUFFERED,
    BENCH_STDIO_CHAR,
    BENCH_STDIO_BUFFERED
} BenchmarkMethod;

/* Reject source aliases before truncation. The buffer size is in bytes. */
int benchmark_copy(
    const char *source,
    const char *target,
    BenchmarkMethod method,
    size_t buffer_size
);

int cmd_mycat_bench(int argc, char **argv);

#endif
