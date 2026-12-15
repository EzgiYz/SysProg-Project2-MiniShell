# Module Documentation — Mini-Shell & Redirection (Ezgi)

## 1. Architecture & Files
- `src/main.c`: Entry point invoking `shell_run()`.
- `src/shell.c` (`include/shell.h`): Interactive/batch `getline()` loop, quote-aware tokenizer (`shell_parse`), command execution (`shell_execute`), built-in dispatch, parent `myumask` FD save/restore, and cleanup (`shell_free_command`).
- `src/redirection.c` (`include/redirection.h`): Sequential left-to-right descriptor setup (`redirection_apply`) supporting `<`, `>`, `>>`, `2>`, `N>`, and `2>&1`.

## 2. Design Decisions & Error Paths
- **Process model:** External commands and non-stateful built-ins (`myls`, `mydu`, `mylink`, `mysymlink`, `myreadlink`, `mychmod`, `myunlink`, `mycat_bench`) run in a `fork()` child after `redirection_apply()`, while the parent waits with `waitpid()` (retrying on `EINTR`). Standard streams are flushed before `fork()` and before child `_exit()` to prevent duplicate buffered output.
- **Persistent `myumask`:** Executed in the parent process so mask updates persist across subsequent commands. If redirections are supplied with `myumask`, affected parent FDs are saved via `fcntl(..., F_DUPFD_CLOEXEC, ...)` above the target FD range and restored after flushing `stdout`/`stderr`.
- **Resource & error handling:** Temporary FDs returned by `open()` are closed after `dup2()` only when `fd != target_fd`. Syntax errors (unclosed quotes, missing redirection target, invalid FD, empty command with redirections), `ENOENT` (`127`), `EACCES` (`126`), and `open()`/`dup2()` failures print descriptive diagnostics to `stderr` and leave the shell alive.

## 3. Verification Evidence
- **Strict build:** `make clean && make CFLAGS="-std=c11 -Wall -Wextra -Wpedantic -Werror -g"` — 0 warnings, 0 errors.
- **Automated suite (`./tests/test_shell.sh`):** 11/11 PASS (waitpid order, `>`, `>>`, `<`, `2>`, `> out 2>&1`, `2>&1 > out`, `3>`, `9>`, quotes/empty lines, adjacent operators, parent FD restore, error survival).
- **Valgrind (`--leak-check=full --show-leak-kinds=all --track-fds=yes`):** Parent exited with `0 bytes in 0 blocks` (`31 allocs, 31 frees`), `3 open (3 std)` FDs, `ERROR SUMMARY: 0 errors` (`VALGRIND_EXIT=0`).
- **E1 experiment (`./tests/run_e1.sh`):** 6/6 PASS (details in `doc/experiments/E1.md`).

## 4. Demo Commands
```bash
make clean && make
./tests/test_shell.sh
./tests/run_e1.sh
./minishell
# Inside minishell:
# echo "hello > world" > demo.txt
# echo second >> demo.txt
# cat < demo.txt
# exit
```
