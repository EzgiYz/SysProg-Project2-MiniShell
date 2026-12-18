# Mini-Shell and File Descriptor Redirection

## Design and Implementation

The shell reads each line with `getline()`. The parser preserves quoted text, builds a null-terminated `argv` array and stores redirections separately in their original order. On a syntax error, it releases partial allocations and returns to the input loop.

For external commands and non-stateful built-ins, the shell calls `fork()`. The child applies `<`, `>`, `>>`, `2>`, `N>` and `2>&1` from left to right before calling `execvp()` or a built-in function. The parent waits with `waitpid()`. If `open()` returns the requested descriptor, the child keeps it open. Otherwise, it calls `dup2()` and closes the temporary descriptor.

The shell runs `myumask` in the parent so subsequent commands can inherit the mask. It saves affected descriptors before redirection and checks buffered output before restoring them. Child built-ins also check for output errors before calling `_exit()`.

## E1: Redirection Order

RQ1 asks how operator order affects the destinations of standard output and standard error. H4 predicts that reversing `> out.txt` and `2>&1` changes where standard error goes.

The test script `tests/run_e1.sh` ran in a temporary ext4 directory on Linux 6.18.58.1 under WSL2 (x86-64), using GCC 13.3.0. In the two cases testing H4, only the operator order changed. The same helper wrote and flushed `OUT` to stdout, then wrote and flushed `ERR` to stderr. The script captured the shell's original stdout and stderr separately and inspected each target file.

**Table 1. Observed output by destination in E1.** A dash denotes an empty capture. The final two cases use a helper that writes directly to the specified descriptor.

| Command | Original stdout | Original stderr | Target file content |
|---|---|---|---|
| `helper > out.txt` | — | ERR | OUT |
| `helper 2> err.txt` | OUT | — | ERR |
| `helper > out.txt 2>&1` | — | — | OUT then ERR |
| `helper 2>&1 > out.txt` | ERR | — | OUT |
| `helper_fd 3 FD3 3> fd3.txt` | — | — | FD3 |
| `helper_fd 9 FD9 9> fd9.txt` | — | — | FD9 |

All six cases matched their expected results. In Table 1, rows 3 and 4 show that reversing the operators moved only `ERR`. The call `dup2(1, 2)` makes descriptor 2 refer to the open file description currently associated with descriptor 1. In row 3, descriptor 1 already points to the file. In row 4, descriptor 2 retains the original stdout destination when the shell subsequently redirects descriptor 1. These observations support H4.

## Validation

The strict C11 build passed with `-Wall -Wextra -Wpedantic -Werror`. All 11 shell tests passed. Redirecting `myls -F .` to `/dev/full` produced a write error, and the shell executed the next command. In a separate check, changing one expected value in a temporary copy of the E1 script produced one failure, five passes and exit status 1.

In the post-fix Valgrind run, the parent freed all 27 allocations and exited with only the three standard descriptors open. Valgrind reported zero errors. The two reported child processes retained 248 and 168 bytes of reachable memory, respectively, with no definitely, indirectly or possibly lost blocks.

## Limitations

The helper's explicit flushes control the order of the two messages. Other programs may buffer output differently. The shell omits pipelines, background execution and variable expansion. The parent descriptor restoration test passed. Mask persistence across commands still requires verification with the integrated file operations module.

## Conclusion

Preserving operator order in the parser lets the executor reproduce the observed routing of standard error. Capturing both original streams alongside the file contents made the difference between the two orders directly observable.
