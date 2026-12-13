#include <stdio.h>

#include "benchmark.h"

int benchmark_copy(
    const char *source,
    const char *target,
    BenchmarkMethod method,
    size_t buffer_size)
{
    (void)source;
    (void)target;
    (void)method;
    (void)buffer_size;

    /* TODO(Ayberk): Implement four copy methods. */

    fprintf(stderr, "Benchmark not implemented.\n");
    return 1;
}

int cmd_mycat_bench(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    /* TODO(Ayberk): Implement benchmark command. */

    fprintf(stderr, "mycat_bench not implemented.\n");
    return 1;
}
