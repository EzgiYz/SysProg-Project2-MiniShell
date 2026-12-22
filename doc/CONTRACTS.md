# Module Interface Contracts

## Command Functions

All built-in command functions use:

int cmd_name(int argc, char **argv);

- argv[0] contains the command name.
- argc includes the command name.
- argv[argc] must be NULL.
- Return 0 on success.
- Return a nonzero value on failure.
- Print normal output to stdout.
- Print descriptive errors to stderr.
- Command functions must not terminate the shell.
- Borrowed argv strings must not be freed or retained.

## Shell Parser

- Return 0 on successful parsing.
- Return a nonzero value on invalid syntax.
- Preserve redirection order.
- Exclude redirection tokens from command arguments.
- Terminate argv with NULL.
- Release partial allocations on failure.
- shell_free_command releases parser-owned resources.

## Redirection

- Apply operators from left to right.
- Return 0 on success and nonzero on failure.
- Close temporary file descriptors.
- Do not close a descriptor when it is already
  equal to the intended target descriptor.
- Preserve the shell's original descriptors.

## Process Management

- Execute external commands with fork and execvp.
- Wait for child processes using waitpid.
- Execute myumask in the parent process.
- Save and restore parent descriptors if a parent
  built-in uses redirection.
- Flush buffered output before restoring descriptors.

## Directory Module

- Use logical file size in bytes.
- Track regular files by device and inode.
- Track visited directories separately.
- Do not follow symbolic links by default.
- The -n option disables regular-file deduplication,
  not directory cycle prevention.

## Benchmark Module

- Use separate source and target files.
- Reject identical source and target inodes.
- Verify output size and content.
- Handle short writes and I/O errors.
- Close all descriptors and streams.

## Shared Rules

- C11 and POSIX.1-2008.
- No external C libraries.
- No unexplained compiler warnings.
- Release all allocated resources.
- Use isolated temporary test directories.
- Shared interface changes require team agreement.
