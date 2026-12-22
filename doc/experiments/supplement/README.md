# E4 supplement | Linux write counts and larger copies

The original E4 measurements use a 20 MiB input under WSL2. This separate run isolates the copy routine and tests both configurable methods on a larger input. Do not pool the two datasets.

From the repository root, run `bash scripts/check_io.sh > /tmp/minishell-io.csv`. The probe requires Linux with readable /proc/self/io, GCC, Python 3 and at least 1100 MiB available in /dev/shm. The recorded system used Debian 13 x86_64, Linux 6.18.64, AMD EPYC 9V74, GCC 14.2.0 with -g -O0 and tmpfs.

For each size the script creates one random source. Each configuration copies it three times to fresh paths in a fixed order. CLOCK_MONOTONIC and getrusage measure cmd_mycat_bench through close. Source creation, startup, size and byte verification are outside the timed region. All 33 copies matched. [Raw runs](io.csv) include the process-wide syscw difference across each copy. This is a count of kernel write operations, not a trace of individual operations or a measure of physical disk activity.

| MiB | Method | Buffer (B) | Mean wall (ms) | Mean user (ms) | Mean system (ms) | Writes per run |
|---:|:---|---:|---:|---:|---:|---:|
| 20 | B | 128 | 68.33 | 7.21 | 61.08 | 163840 |
| 20 | C | 1 | 148.84 | 135.00 | 13.78 | 5120 |
| 20 | D | 128 | 11.37 | 1.87 | 9.51 | 5120 |
| 512 | B | 128 | 1676.70 | 188.75 | 1483.13 | 4194304 |
| 512 | B | 1024 | 299.11 | 43.12 | 255.82 | 524288 |
| 512 | B | 8192 | 155.42 | 6.82 | 148.55 | 65536 |
| 512 | B | 65536 | 126.08 | 0.78 | 125.19 | 8192 |
| 512 | D | 128 | 277.63 | 103.90 | 173.73 | 131072 |
| 512 | D | 1024 | 220.12 | 24.43 | 195.59 | 131072 |
| 512 | D | 8192 | 179.70 | 6.56 | 172.98 | 131071 |
| 512 | D | 65536 | 126.46 | 3.41 | 122.93 | 16383 |

At 20 MiB, C and D-128 each averaged 4096 bytes per kernel write. B-128 averaged 128 bytes. The library combined small requests on this system. The observed 4 KiB average is not a portable guarantee. At 512 MiB the largest reduction for B occurred between 128 and 1024 bytes. B and D were within 0.4 ms at 65536 bytes. Three fixed-order trials on tmpfs cannot establish a general performance ranking.
