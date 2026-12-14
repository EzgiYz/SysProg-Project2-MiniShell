# Directory Management and Inode Analysis

## 1. Module Overview

The directory module provides directory listing and logical
file size analysis using C11 and POSIX filesystem interfaces.

The module implements:

- myls -F [directory]
- mydu [directory]
- mydu -n [directory]

The default directory is the current working directory.

## 2. Public Interface

Header: include/dir_manager.h

    int cmd_myls(int argc, char **argv);
    int cmd_mydu(int argc, char **argv);

Both functions return zero on success and a nonzero value
on failure.

Normal output is written to stdout, while errors are
reported through stderr.

## 3. Directory Listing

The myls command performs the following operations:

1. Validates command arguments.
2. Opens the requested directory using opendir.
3. Reads directory entries using readdir.
4. Excludes the current and parent directory entries.
5. Copies entry names into a dynamic array.
6. Closes the directory stream.
7. Sorts names using qsort.
8. Retrieves metadata using lstat.
9. Prints classified file names.
10. Releases allocated memory.

### Classification

| File Type | Suffix |
|-----------|--------|
| Directory | / |
| Executable regular file | * |
| Symbolic link | @ |
| Other files | None |

Symbolic links are classified without following their targets.

## 4. Logical Size Analysis

The mydu command calculates the total logical size of
regular files using the st_size field.

Directories, symbolic links and other non-regular files
are excluded from the total.

Physical disk allocation is not measured.

## 5. Inode Tracking

Regular files are identified using the combination of:

- st_dev: filesystem device identifier.
- st_ino: inode number.

The combination is necessary because different filesystems
may contain identical inode numbers.

An open-addressing hash set with linear probing is used
to detect duplicate inode identities.

The initial hash table capacity is 64 entries.
The capacity doubles when the load factor reaches 75%.

Under suitable hashing conditions, insertion and lookup
have expected amortized constant-time complexity.

## 6. Iterative Directory Traversal

Directory traversal is implemented using a dynamically
allocated path stack.

Subdirectory paths are pushed onto the stack while the
current directory is being processed.

The current directory stream is closed before processing
the next directory.

This approach avoids recursive function calls and keeps
the number of simultaneously open directory streams low.

Separate inode sets are maintained for regular files
and visited directories.

## 7. No-Tracking Mode

The -n option disables regular-file inode deduplication.

Hard-linked directory entries are therefore counted
individually.

Directory inode tracking remains enabled to prevent
repeated directory traversal.

## 8. Error Handling

The implementation checks:

- Invalid command arguments.
- Directory access failures.
- Metadata retrieval failures.
- Directory reading failures.
- Memory allocation failures.
- Dynamic capacity overflow.
- Total logical size overflow.

Recoverable traversal errors are reported while processing
continues whenever possible.

A nonzero exit status indicates command failure or
incomplete traversal.

## 9. Resource Management

Dynamically allocated file names, path strings, hash tables
and stack entries are released after use.

Directory streams are closed using closedir.

Memory management was evaluated using Valgrind.

## 10. Validation Results

| Validation | Result |
|------------|--------|
| Automated functional tests | 31/31 passed |
| Deep directory traversal | 100 levels passed |
| Low file descriptor limit | 16 descriptors passed |
| Hash table expansion | Passed |
| Valgrind checks | 3/3 passed |
| Memory leaks in tested cases | 0 bytes |
| E2 performance measurements | 18/18 valid |
| E3 inode accuracy fixtures | 6/6 passed |

## 11. Experimental Evaluation

E2 evaluates the effects of file count and directory depth
on traversal execution time.

E3 evaluates the effects of inode tracking on logical
file size calculation accuracy.

Detailed methods, results and figures are available in:

- ../experiments/E2.md
- ../experiments/E3.md

## 12. Limitations

The implementation assumes a relatively stable filesystem
during traversal.

Concurrent filesystem modifications may introduce race
conditions between metadata inspection and directory access.

Symbolic links encountered during traversal are not followed.

The implementation uses full path strings and remains
subject to operating system pathname length restrictions.

The module calculates logical file size rather than
physical storage consumption.

## 13. Reproduction

Build:

    make

Functional tests:

    bash tests/test_directory.sh

Memory checks:

    bash scripts/check_directory_memory.sh

Experimental measurements:

    bash scripts/run_e2.sh
    bash scripts/run_e3.sh

Install analysis dependencies:

    python -m pip install -r scripts/requirements-analysis.txt

Generate experiment figures:

    python scripts/plot_e2.py
    python scripts/plot_e3.py

Note: Running the experiment scripts replaces the
existing raw experiment CSV files.
