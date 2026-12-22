#!/usr/bin/env bash
# Build with make first. Use --full for the final integration check.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
mode=${1:---core}
if (( $# > 1 )) || [[ $mode != --core && $mode != --full ]]; then
    echo "Usage: bash tests/test_suite.sh [--core|--full]" >&2
    exit 2
fi
if [[ ! -x "$root/minishell" ]]; then
    echo "FAIL: build minishell with make first" >&2
    exit 1
fi

work=$(mktemp -d /tmp/minishell-suite.XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
export TMPDIR="$work" LC_ALL=C
passed=0
failed=0
skipped=0

# Keep running after a failed group so the summary covers every module.
run_group() {
    local name=$1
    shift
    printf '\n=== %s ===\n' "$name"
    if "$@"; then
        echo "PASS: $name"
        passed=$((passed + 1))
    else
        echo "FAIL: $name (exit $?)" >&2
        failed=$((failed + 1))
    fi
}

run_script() {
    local script="$root/tests/$1"
    if [[ ! -f "$script" ]]; then
        echo "Missing tests/$1" >&2
        return 1
    fi
    bash "$script"
}

# Exercise shell dispatch and redirection, not just the directory driver.
directory_integration() {
    "$root/minishell" <commands >out 2>err || return 1
    if [[ -s err || -s out ]]; then
        cat err out >&2
        return 1
    fi
    diff -u expected listing || return 1
    grep -Fxq 'Total bytes: 150' tracked || { echo 'Expected 150 tracked bytes'; return 1; }
    grep -Fxq 'Total bytes: 250' untracked || { echo 'Expected 250 untracked bytes'; return 1; }
}

mkdir -p tree/sub
printf '%0100d' 0 >tree/a
ln tree/a tree/b
printf '%050d' 0 >tree/sub/c
printf 'a\nb\nsub/\n' >expected
cat >commands <<'COMMANDS'
myls -F tree > listing
mydu tree > tracked
mydu -n tree > untracked
COMMANDS

run_group Shell run_script test_shell.sh
run_group Directory run_script test_directory.sh
run_group E1 run_script run_e1.sh
run_group "Shell + directory" directory_integration
if [[ $mode == --full || -f "$root/tests/test_file_ops.sh" || -f "$root/tests/test_benchmark.sh" ]]; then
    run_group "File operations" run_script test_file_ops.sh
    run_group "Benchmark" run_script test_benchmark.sh
    run_group "Shell + file operations" run_script test_file_integration.sh
else
    echo "SKIP: file operations, benchmark and shell integration (core mode)"
    skipped=3
fi

printf '\nGroups (%s): %d passed, %d failed, %d skipped\n' "$mode" "$passed" "$failed" "$skipped"
if (( failed > 0 )); then
    exit 1
fi
