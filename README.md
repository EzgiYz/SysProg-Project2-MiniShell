# Custom Mini-Shell and File System Analysis Tool

Sakarya University · Software Engineering · System Programming Project 2 · Fall 2026–2027

This C11 mini-shell runs external commands, redirects file descriptors and inspects directory trees on Linux. The examples below demonstrate how redirection order changes the destination of an error message and how hard links affect logical file size.

## Build and run

Use Linux or Ubuntu under WSL2 with GCC, GNU Make and Bash. The executable uses C and POSIX.1-2008 interfaces. Tests also use standard Linux command-line tools including GNU coreutils and diff.

From the project root, run the following in Bash.

```bash
make all
./minishell
```

At the mini-shell prompt, try the following commands. Use `exit` or Ctrl+D to close the shell.

```text
echo "one argument with spaces"
myls -F src
mydu src
exit
```

Plain `make` also builds `minishell`. Use `make clean` to remove the executable and build directory. Use `make rebuild` for a clean build.

## Commands

| Command | Behavior |
|---|---|
| External command with arguments | Looks up the executable using `execvp()` and waits for it to finish. |
| `myls -F [directory]` | Sorts entries by name. Marks directories with `/`, symbolic links with `@` and executable regular files with `*`. |
| `mydu [directory]` | Sums regular-file logical sizes. Counts each device and inode pair once and skips symbolic links. |
| `mydu -n [directory]` | Counts each regular-file name separately. Directory tracking remains enabled. |
| `mylink source target` | Adds a hard link to the source inode. |
| `mysymlink target link_name` | Creates a symbolic link. |
| `myreadlink link_name` | Prints the stored link target. |
| `mychmod mode file` | Changes the file mode using octal digits. |
| `myumask mask` | Sets the creation mask for subsequent commands in the same session. |
| `myunlink file` | Removes one directory entry. |
| `mycat_bench source target method buffer` | Runs one copy configuration. The buffer argument is in bytes. |
| `exit` | Ends the session. |

The default directory is `.`. A blank line has no effect. Single and double quotes group arguments and preserve literal redirection operators.

## Redirection

| Operator | Example | Effect |
|---|---|---|
| `>` | `echo first > out.txt` | Creates or truncates the output file. |
| `>>` | `echo second >> out.txt` | Appends to the output file. |
| `<` | `cat < out.txt` | Reads standard input from the file. |
| `2>` | `ls missing 2> err.txt` | Sends standard error to a file. |
| `2>&1` | `ls . missing > both.txt 2>&1` | Copies the current standard output destination to standard error. |
| `N>` | `sh -c 'echo FD3 >&3' 3> fd3.txt` | Opens a file on descriptor N. Here external `sh` writes to descriptor 3. |

Keep the descriptor number next to the operator. For example, `2> err.txt` redirects stderr, while `2 > err.txt` passes `2` as an argument and redirects stdout.

Use separate input and output files. Opening the same file through a different hard link can still truncate the source.

### Try redirection order, hard links and persistent permissions

Run this block in Bash after building. It creates a temporary directory and removes it on exit. The commands between the two `DEMO` markers run inside the mini-shell.

```bash
(
    set -e
    bin="$PWD/minishell"
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    cd "$work"
    mkdir tree
    printf abc > tree/a
    ln tree/a tree/b
    "$bin" <<'DEMO'
sh -c 'echo OUT; echo ERR >&2' > both.txt 2>&1
sh -c 'echo OUT; echo ERR >&2' 2>&1 > only.txt
myls -F tree
mydu tree
mydu -n tree
myumask 027 > mask.log 2>&1
echo alive
echo first > first.txt
echo second > second.txt
exit
DEMO
    printf 'both.txt\n'
    cat both.txt
    printf 'only.txt\n'
    cat only.txt
    stat -c '%a %n' first.txt second.txt
)
```

The first command writes `OUT` and `ERR` to `both.txt`. The second prints `ERR` to the original stdout and writes only `OUT` to `only.txt`. The shell applies operators left to right. Once `dup2(1, 2)` runs, changing descriptor 1 leaves descriptor 2 attached to its previous destination.

The listing shows `a` and `b`. Both names refer to the same three-byte file, so `mydu` reports 3 bytes and `mydu -n` reports 6. These totals measure logical size in bytes.

The shell runs `myumask` in the parent and restores stdout and stderr afterwards. You should see `alive` in the terminal and `640` for both files on a Linux filesystem with standard permissions and no default ACL. The mask applies to both new files in this session. It leaves the calling Bash session unchanged.

## Copy methods and E4

| Method | Interface | Buffer argument |
|---|---|---|
| A | Single-byte read/write | 1 |
| B | Buffered read/write | 128, 1024, 8192 or 65536 |
| C | fgetc/fputc | 1 |
| D | fread/fwrite | 128, 1024, 8192 or 65536 |

In the mini-shell, run `mycat_bench input.bin copy.bin B 8192` with an existing input and a fresh output path. Check the result with `cmp input.bin copy.bin`.

For the timing experiment, run `bash tests/run_benchmark.sh` in a disposable project copy with GNU time installed at `/usr/bin/time`. The script writes new E4 results and environment files under `doc/experiments/`. It tests ten configurations three times on one 20 MiB binary source. Size and content checks run outside the timed interval. Refresh the summary, figures and report together if replacing the recorded dataset.

## Automated tests

Run the tests as an ordinary user. Root may bypass permission checks. The scripts create fixtures and expected outputs at runtime in temporary directories and clean up afterwards. The tracked tests/testdata and tests/expected directories are placeholders. Test drivers are compiled under build/.

Run `bash tests/test_shell_memory.sh` after building to check process cleanup with Valgrind. For a separate Linux buffering study, see [the supplementary measurements](doc/experiments/supplement/README.md).

```bash
make clean
make test-full CFLAGS="-std=c11 -Wall -Wextra -Wpedantic -Werror -g"
```

| Command | Coverage |
|---|---|
| `make test` | Shell, directory module, E1 and shell-to-directory integration. If either file operations or benchmark tests are present, runs all three remaining groups. If both scripts are absent, skips those three groups. |
| `make test-full` | Requires all seven groups, including file operations, benchmark correctness and shell integration. Timing measurements are separate. |
| `bash tests/run_e1.sh` | After building, prints the environment and six expected versus observed redirection cases. |

The integration check expects 150 bytes with inode tracking and 250 without it. A failed group makes the suite return a nonzero status. The summary counts groups, not individual cases. For a complete run, look for `Groups (--full): 7 passed, 0 failed, 0 skipped`.

[GitHub Actions](.github/workflows/ci.yml) runs the full suite on pushes to `main` and pull requests targeting `main`. Other configured events run the core suite.

## Live demonstration

After building, run `bash scripts/demo.sh` from the project root. To demonstrate one module, append `shell`, `directory` or `fileops`. The demo uses temporary fixtures. The file operations section checks four small copies and prints the recorded E4 means. It does not replace the measured dataset.

## Team and experiments

| Member | Responsibility | Evidence |
|---|---|---|
| Ezgi | Shell, redirection and integration coordination | [Shell design](doc/modules/shell.md) · [E1 – Redirection order](doc/experiments/E1.md) |
| Serra | Directory traversal and inode tracking | [Directory design](doc/modules/directory.md) · [E2 – Traversal](doc/experiments/E2.md) · [E3 – Hard links](doc/experiments/E3.md) |
| Ayberk | File operations and I/O benchmarking | [E4 – Copy performance](doc/experiments/E4.md) |

See the [team plan](doc/team/00_Team_Plan.md), [Ezgi's tasks](doc/team/01_Ezgi.md), [Serra's tasks](doc/team/02_Serra.md), [Ayberk's tasks](doc/team/03_Ayberk.md) and [module contracts](doc/CONTRACTS.md). Submit feature branches to `develop` through reviewed pull requests. Use `main` for the release.

## Limitations

- There is no built-in `cd`. An external process cannot change its parent's working directory.
- Standalone `|` and `&` are ordinary arguments. The parser recognizes descriptor duplication such as `2>&1`. It does not create pipelines or background jobs.
- Quoting groups text. Backslashes do not escape characters. Variable expansion and job control are unsupported.
- The shell uses the default SIGINT behavior. In an ordinary foreground terminal, Ctrl+C can terminate the shell along with the command.
- `mydu` rejects a starting path whose final component is a symbolic link when passed without a trailing slash. It skips symbolic links encountered during traversal.

## Project report

The [technical report](doc/Project_Report.pdf) contains the experimental controls, results and limitations. Use `make clean` before packaging.
