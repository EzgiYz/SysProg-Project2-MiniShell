# Directory Management and Inode Analysis

## Design and Implementation

The directory module implements the myls -F, mydu,
and mydu -n commands using C11 and POSIX interfaces.

The myls command reads directory entries using opendir
and readdir, stores their names in a dynamic array,
and sorts them using qsort. File types are determined
using lstat. Directories, executable regular files,
and symbolic links are marked with /, *, and @,
respectively.

The mydu command calculates the logical size of regular
files using st_size. An iterative path stack is used
instead of recursive directory traversal, allowing each
directory stream to be closed before processing another
directory.

Separate hash sets track regular files and visited
directories using the combination of st_dev and st_ino.
The hash sets use open addressing, linear probing,
and dynamic resizing at a 75% load factor.

The -n option disables regular-file deduplication while
preserving directory tracking.

## E2: Directory Traversal Performance

Two experimental series investigated the effects of
file count and directory depth on execution time.
Each condition was measured three times after a warm-up
execution.

| Files | Depth | Mean Time (ms) | Std. Dev. (ms) |
|---:|---:|---:|---:|
| 100 | 5 | 2.5479 | 0.2331 |
| 1000 | 5 | 4.0904 | 0.7868 |
| 5000 | 5 | 8.4423 | 1.2856 |
| 1000 | 1 | 2.8564 | 0.5023 |
| 1000 | 5 | 3.1163 | 0.6479 |
| 1000 | 20 | 3.3085 | 0.0752 |

Increasing the file count from 100 to 5000 increased
mean execution time by approximately 3.31 times.

The depth 1 to 20 mean increased by 0.4521 ms (15.83%).
At 1,000 files and depth 5, independent series A and B differed by
0.9741 ms (4.0904 versus 3.1163 ms). That discrepancy exceeds the
observed depth change. These runs cannot reliably separate a depth
effect from measurement noise.

File count had a greater observed impact on execution
time under the tested conditions.

The two experimental series were measured separately.
Differences between equivalent configurations indicate
measurement variability.

Process startup, measurement overhead, filesystem
caching, and scheduling may influence these results.

Suggested figures:

- doc/experiments/figures/E2_file_count.png
- doc/experiments/figures/E2_directory_depth.png

## E3: Inode Tracking Accuracy

Six fixtures were evaluated using inode tracking
enabled and disabled.

| Fixture | Expected (B) | Tracked (B) | Untracked (B) | Untracked Error |
|---|---:|---:|---:|---:|
| Empty | 0 | 0 | 0 | N/A |
| No links | 200 | 200 | 200 | 0% |
| Single link | 150 | 150 | 250 | 66.67% |
| Multiple links | 150 | 150 | 450 | 200% |
| Cross-directory | 150 | 150 | 250 | 66.67% |
| Large dataset | 102400 | 102400 | 153600 | 50% |

Inode tracking produced the expected logical size in
all six fixtures. Disabling tracking caused repeated
counting of hard-linked files, resulting in errors
of up to 200%.

These results support H3 regarding the accuracy of
logical size calculation.

Suggested figure:

- doc/experiments/figures/E3_error_comparison.png

## Validation

All 31 automated functional tests passed.

A directory tree containing 100 nested levels was
successfully traversed under a file descriptor limit
of 16.

Valgrind reported zero memory errors, zero memory
leaks, and no additional open file descriptors in
the three tested command configurations.

## Limitations

The implementation calculates logical file size rather
than physical disk allocation. Concurrent filesystem
modifications may introduce race conditions.

The performance measurements are limited to synthetic
fixtures, the tested filesystem, and three repetitions
per condition.

## Conclusion

The directory module successfully implements classified
directory listing, iterative traversal, and inode-based
logical size calculation.

The experimental results demonstrate the importance
of inode tracking when directory trees contain hard links.
