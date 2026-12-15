#!/usr/bin/env bash

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK=$(mktemp -d)

trap 'rm -rf "$WORK"' EXIT

RESULTS="$ROOT/doc/experiments/results"

mkdir -p "$RESULTS"

command -v valgrind >/dev/null || {
    echo "Valgrind is required."
    exit 1
}

cat > "$WORK/driver.c" <<'DRIVER'
#include <string.h>
#include "dir_manager.h"

int main(int argc, char **argv)
{
    if (argc < 2)
        return 1;

    if (strcmp(argv[1], "myls") == 0)
        return cmd_myls(argc - 1, argv + 1);

    if (strcmp(argv[1], "mydu") == 0)
        return cmd_mydu(argc - 1, argv + 1);

    return 1;
}
DRIVER

gcc -std=c11 \
    -D_POSIX_C_SOURCE=200809L \
    -Wall -Wextra -Wpedantic -Werror -g \
    -I"$ROOT/include" \
    "$WORK/driver.c" \
    "$ROOT/src/dir_manager.c" \
    -o "$WORK/driver"

FIXTURE="$WORK/fixture"

mkdir -p "$FIXTURE/nested"

truncate -s 100 "$FIXTURE/file1.txt"
truncate -s 50 "$FIXTURE/nested/file2.txt"

ln "$FIXTURE/file1.txt" "$FIXTURE/hardlink.txt"

ln -s file1.txt "$FIXTURE/shortcut"
ln -s missing.txt "$FIXTURE/broken"
ln -s .. "$FIXTURE/nested/loop"

touch "$FIXTURE/program"
chmod +x "$FIXTURE/program"

run_check() {
    local name="$1"
    shift

    echo "=== $name ==="

    valgrind \
        --leak-check=full \
        --show-leak-kinds=all \
        --errors-for-leak-kinds=all \
        --track-origins=yes \
        --track-fds=yes \
        --error-exitcode=99 \
        "$WORK/driver" "$@" 2>&1 |
        sed 's/[[:blank:]]*$//' | tee "$RESULTS/valgrind_${name}.txt"

    echo "[PASS] $name"
}

run_check myls myls -F "$FIXTURE"

run_check mydu_tracked mydu "$FIXTURE"

run_check mydu_untracked mydu -n "$FIXTURE"

echo
echo "All memory checks passed."
