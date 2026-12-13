#ifndef BENCHMARK_H
#define BENCHMARK_H

#include <stddef.h>

typedef enum {
    BENCH_SYSCALL_BYTE,
    BENCH_SYSCALL_BUFFERED,
    BENCH_STDIO_CHAR,
    BENCH_STDIO_BUFFERED
} BenchmarkMethod;

int benchmark_copy(
    const char *source,
    const char *target,
    BenchmarkMethod method,
    size_t buffer_size
);

int cmd_mycat_bench(int argc, char **argv);

#endif
