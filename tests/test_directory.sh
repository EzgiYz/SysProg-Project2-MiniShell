#!/usr/bin/env bash

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

WORK=$(mktemp -d)

trap 'chmod -R u+rwx "$WORK"; rm -rf "$WORK"' EXIT

PASSED=0
FAILED=0

pass() {
    printf '[PASS] %s\n' "$1"
    PASSED=$((PASSED + 1))
}

fail() {
    printf '[FAIL] %s\n' "$1"
    FAILED=$((FAILED + 1))
}

assert_equal() {
    local name="$1"
    local expected="$2"
    local actual="$3"

    if [[ "$expected" == "$actual" ]]; then
        pass "$name"
    else
        fail "$name"
        printf 'Expected: %s\n' "$expected"
        printf 'Actual:   %s\n' "$actual"
    fi
}

assert_failure() {
    local name="$1"
    shift

    if "$@" > /dev/null 2>&1; then
        fail "$name"
    else
        pass "$name"
    fi
}

# Independent directory module test driver.

cat > "$WORK/driver.c" <<'DRIVER'
#include <stdio.h>
#include <string.h>

#include "dir_manager.h"

int main(int argc, char **argv)
{
    if (argc < 2) {
        return 1;
    }

    if (strcmp(argv[1], "myls") == 0) {
        return cmd_myls(argc - 1, argv + 1);
    }

    if (strcmp(argv[1], "mydu") == 0) {
        return cmd_mydu(argc - 1, argv + 1);
    }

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

BIN="$WORK/driver"

get_bytes() {
    "$BIN" mydu "$@" | awk '/^Total bytes:/ {print $3}'
}

get_stat() {
    local key="$1"
    shift

    "$BIN" mydu "$@" |
        awk -F ': ' -v key="$key" '$1 == key {print $2}'
}

echo "=== Directory Module Tests ==="

# myls classification and sorting.

LIST="$WORK/list"

mkdir -p "$LIST/documents"

touch "$LIST/zeta.txt"
touch "$LIST/alpha.txt"
touch "$LIST/program"

chmod +x "$LIST/program"

ln -s alpha.txt "$LIST/shortcut"
ln -s missing.txt "$LIST/broken_link"

EXPECTED=$(printf '%s\n' \
    "alpha.txt" \
    "broken_link@" \
    "documents/" \
    "program*" \
    "shortcut@" \
    "zeta.txt")

ACTUAL=$("$BIN" myls -F "$LIST")

assert_equal "myls classification and sorting" \
    "$EXPECTED" "$ACTUAL"

ACTUAL=$(cd "$LIST" && "$BIN" myls -F)

assert_equal "myls default directory" \
    "$EXPECTED" "$ACTUAL"

assert_failure "myls missing option" \
    "$BIN" myls

assert_failure "myls invalid option" \
    "$BIN" myls -x

assert_failure "myls nonexistent directory" \
    "$BIN" myls -F "$WORK/missing"

# Empty directory.

EMPTY="$WORK/empty"
mkdir "$EMPTY"

assert_equal "myls empty directory" \
    "" "$("$BIN" myls -F "$EMPTY")"

assert_equal "mydu empty directory" \
    "0" "$(get_bytes "$EMPTY")"

# Hard links and symbolic links.

TREE="$WORK/tree"

mkdir -p "$TREE/nested"

truncate -s 100 "$TREE/file1.txt"

ln "$TREE/file1.txt" "$TREE/hardlink.txt"

truncate -s 50 "$TREE/nested/file2.txt"

ln -s file1.txt "$TREE/shortcut"
ln -s .. "$TREE/nested/loop"
ln -s missing.txt "$TREE/broken"

assert_equal "mydu hard link deduplication" \
    "150" "$(get_bytes "$TREE")"

assert_equal "mydu -n counts hard links" \
    "250" "$(get_bytes -n "$TREE")"

assert_equal "mydu duplicate counter" \
    "1" "$(get_stat "Duplicate files skipped" "$TREE")"

assert_equal "mydu -n duplicate counter" \
    "0" "$(get_stat "Duplicate files skipped" -n "$TREE")"

assert_equal "mydu symbolic links skipped" \
    "3" "$(get_stat "Symbolic links skipped" "$TREE")"

assert_equal "mydu directory counter" \
    "2" "$(get_stat "Directories" "$TREE")"

assert_equal "mydu regular file counter" \
    "3" "$(get_stat "Regular files" "$TREE")"

assert_equal "mydu error counter" \
    "0" "$(get_stat "Errors" "$TREE")"

ACTUAL=$(cd "$TREE" && get_bytes)

assert_equal "mydu default directory" \
    "150" "$ACTUAL"

ACTUAL=$(cd "$TREE" && get_bytes -n)

assert_equal "mydu -n default directory" \
    "250" "$ACTUAL"

# Directory without hard links.

NO_LINK="$WORK/no_links"

mkdir -p "$NO_LINK/nested"

truncate -s 120 "$NO_LINK/file1.txt"

truncate -s 80 "$NO_LINK/nested/file2.txt"

assert_equal "mydu without hard links" \
    "200" "$(get_bytes "$NO_LINK")"

assert_equal "mydu -n without hard links" \
    "200" "$(get_bytes -n "$NO_LINK")"

# Non-regular files must be ignored.

mkfifo "$NO_LINK/test_fifo"

assert_equal "mydu ignores FIFO" \
    "200" "$(get_bytes "$NO_LINK")"

# Deep directory traversal.

DEEP="$WORK/deep"

mkdir "$DEEP"

CURRENT="$DEEP"

for ((i=1; i<=100; i++)); do
    CURRENT="$CURRENT/d"
    mkdir "$CURRENT"
    truncate -s 10 "$CURRENT/file.txt"
done

assert_equal "mydu deep directory traversal" \
    "1000" "$(get_bytes "$DEEP")"

ACTUAL=$( (ulimit -n 16; get_bytes "$DEEP") )

assert_equal "mydu with low FD limit" \
    "1000" "$ACTUAL"

# Trigger inode hash set expansion.

LARGE="$WORK/large"

mkdir "$LARGE"

for ((i=1; i<=1000; i++)); do
    truncate -s 10 "$LARGE/file_$i"
done

assert_equal "mydu inode hash set expansion" \
    "10000" "$(get_bytes "$LARGE")"

ln "$LARGE/file_500" "$LARGE/duplicate"

assert_equal "mydu deduplication after hash expansion" \
    "10000" "$(get_bytes "$LARGE")"

assert_equal "mydu -n after hash expansion" \
    "10010" "$(get_bytes -n "$LARGE")"

# Invalid arguments.

assert_failure "mydu nonexistent directory" \
    "$BIN" mydu "$WORK/missing"

assert_failure "mydu regular file as directory" \
    "$BIN" mydu "$TREE/file1.txt"

assert_failure "mydu invalid option" \
    "$BIN" mydu -x

assert_failure "mydu excessive arguments" \
    "$BIN" mydu -n "$TREE" extra

# Permission errors.

if [[ "$(id -u)" != "0" ]]; then
    DENIED="$WORK/denied"

    mkdir "$DENIED"

    touch "$DENIED/file.txt"

    chmod 000 "$DENIED"

    assert_failure "myls permission denied" \
        "$BIN" myls -F "$DENIED"

    assert_failure "mydu permission denied" \
        "$BIN" mydu "$DENIED"

    chmod 700 "$DENIED"
else
    echo "[SKIP] Permission tests require non-root user"
fi

echo
echo "=== Test Summary ==="
echo "Passed: $PASSED"
echo "Failed: $FAILED"
echo "Total:  $((PASSED + FAILED))"

if [[ "$FAILED" -ne 0 ]]; then
    exit 1
fi

exit 0
