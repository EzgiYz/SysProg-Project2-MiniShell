#include "benchmark.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <time.h>

/* Read the process counter before printing any results. This counts write
 * operations at the kernel boundary, including the final stream flush. */
static long long writes(void)
{
    FILE *f = fopen("/proc/self/io", "r");
    if (!f) { perror("/proc/self/io"); exit(1); }
    char line[128];
    long long n = -1;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "syscw: %lld", &n) == 1) break;
    if (fclose(f) || n < 0) { fputs("Cannot read syscw\n", stderr); exit(1); }
    return n;
}

static double ms(struct timeval a, struct timeval b)
{
    return 1000.0 * (b.tv_sec - a.tv_sec) + (b.tv_usec - a.tv_usec) / 1000.0;
}

int main(int argc, char **argv)
{
    struct timespec t0, t1;
    struct rusage u0, u1;
    long long before = writes();
    if (getrusage(RUSAGE_SELF, &u0) || clock_gettime(CLOCK_MONOTONIC, &t0)) return 1;
    if (cmd_mycat_bench(argc, argv)) return 1;
    if (clock_gettime(CLOCK_MONOTONIC, &t1) || getrusage(RUSAGE_SELF, &u1)) return 1;
    long long count = writes() - before;
    printf("%.6f,%.6f,%.6f,%lld\n",
           1000.0 * (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e6,
           ms(u0.ru_utime, u1.ru_utime), ms(u0.ru_stime, u1.ru_stime), count);
    return 0;
}
