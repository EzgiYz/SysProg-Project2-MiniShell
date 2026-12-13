# Custom Mini-Shell and File System Analysis Tool

Sakarya University - Software Engineering Department
System Programming Term Project 2 (2026-2027)

## Project Objective

Develop a modular mini-shell and file system analysis
application using C and POSIX system calls on Linux.

## Team Members

| Member | Responsibility | Experiments |
|--------|----------------|-------------|
| Ezgi | Mini-shell, redirection and coordination | E1 |
| Serra | Directory traversal and inode analysis | E2, E3 |
| Ayberk | File operations and I/O benchmark | E4 |

## Core Modules

- Mini-shell and command parsing
- Process creation and management
- File descriptor redirection
- Directory listing and recursive size analysis
- Hard link and symbolic link operations
- File permissions and unlink operations
- I/O buffering benchmark

## Development Environment

- Linux / Ubuntu 24.04 LTS
- C and POSIX
- GCC
- GNU Make
- Git and GitHub
- Valgrind

## Development Workflow

Feature branches -> develop -> main

All development changes must be submitted through
pull requests and reviewed before merging.

## Project Status

Initial repository setup.

## Submission Deadline

December 22, 2026.

## Team Documentation

- [Team Plan](doc/team/00_Team_Plan.md)
- [Ezgi - Shell and Redirection](doc/team/01_Ezgi.md)
- [Serra - Directory and Inode Analysis](doc/team/02_Serra.md)
- [Ayberk - File Operations and Benchmark](doc/team/03_Ayberk.md)
- [Module Interface Contracts](doc/CONTRACTS.md)

## Build Instructions

Build the application:

    make

Run the application:

    ./minishell

Remove build artifacts:

    make clean

## Implementation Status

The project foundation contains shared interfaces
and compilable module placeholders.

Core module implementations and experimental
validations are pending.
