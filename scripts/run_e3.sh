#!/usr/bin/env bash

set -euo pipefail

export LC_ALL=C

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
RESULTS="$ROOT/doc/experiments/results"

mkdir -p "$RESULTS"

WORK=$(mktemp -d)

trap 'rm -rf "$WORK"' EXIT

CSV="$RESULTS/E3_raw.csv"

cat > "$WORK/driver.c" <<'DRIVER'
#include "dir_manager.h"

int main(int argc, char **argv)
{
    return cmd_mydu(argc, argv);
}
DRIVER

gcc -std=c11 \
    -D_POSIX_C_SOURCE=200809L \
    -Wall -Wextra -Wpedantic -Werror -g \
    -I"$ROOT/include" \
    "$WORK/driver.c" \
    "$ROOT/src/dir_manager.c" \
    -o "$WORK/mydu"

BIN="$WORK/mydu"

echo "fixture,expected_bytes,tracked_bytes,untracked_bytes,difference_bytes,tracked_error_percent,untracked_error_percent" > "$CSV"

get_bytes() {
    "$BIN" "$@" | awk '/^Total bytes:/ {print $3}'
}

error_percent() {
    local expected="$1"
    local actual="$2"

    if [[ "$expected" -eq 0 ]]; then
        echo "N/A"
    else
        awk -v e="$expected" -v a="$actual" \
            'BEGIN {
                d = a - e
                if (d < 0) d = -d
                printf "%.4f", (d / e) * 100
            }'
    fi
}

run_case() {
    local name="$1"
    local path="$2"
    local expected="$3"
    local expected_untracked="$4"

    local tracked
    local untracked
    local difference
    local tracked_error
    local untracked_error

    tracked=$(get_bytes "$path")
    untracked=$(get_bytes -n "$path")

    difference=$((untracked - tracked))

    tracked_error=$(error_percent "$expected" "$tracked")
    untracked_error=$(error_percent "$expected" "$untracked")

    echo "$name,$expected,$tracked,$untracked,$difference,$tracked_error,$untracked_error" >> "$CSV"

    if [[ "$tracked" != "$expected" ||
          "$untracked" != "$expected_untracked" ]]; then

        echo "[FAIL] $name"
        exit 1
    fi

    echo "[PASS] $name"
    echo "  Expected:  $expected bytes"
    echo "  Tracked:   $tracked bytes"
    echo "  Untracked: $untracked bytes"
    echo "  Difference: $difference bytes"
    echo
}

# Case 1: Empty directory.

mkdir "$WORK/empty"

run_case empty "$WORK/empty" 0 0

# Case 2: No hard links.

mkdir "$WORK/no_links"

truncate -s 120 "$WORK/no_links/a"
truncate -s 80 "$WORK/no_links/b"

run_case no_links "$WORK/no_links" 200 200

# Case 3: Single hard link.

mkdir "$WORK/single_link"

truncate -s 100 "$WORK/single_link/a"
truncate -s 50 "$WORK/single_link/b"

ln "$WORK/single_link/a" "$WORK/single_link/link_a"

run_case single_link "$WORK/single_link" 150 250

# Case 4: Multiple hard links.

mkdir "$WORK/multiple_links"

truncate -s 100 "$WORK/multiple_links/a"
truncate -s 50 "$WORK/multiple_links/b"

for i in 1 2 3; do
    ln "$WORK/multiple_links/a" \
       "$WORK/multiple_links/link_$i"
done

run_case multiple_links \
    "$WORK/multiple_links" 150 450

# Case 5: Hard links across directories.

mkdir -p "$WORK/cross_directory/sub"

truncate -s 100 "$WORK/cross_directory/a"
truncate -s 50 "$WORK/cross_directory/sub/b"

ln "$WORK/cross_directory/a" \
   "$WORK/cross_directory/sub/link_a"

run_case cross_directory \
    "$WORK/cross_directory" 150 250

# Case 6: Larger dataset and hash table expansion.

mkdir "$WORK/large"

for ((i=1; i<=1000; i++)); do
    truncate -s 100 "$WORK/large/file_$i"
done

truncate -s 2400 "$WORK/large/extra"

for ((i=1; i<=512; i++)); do
    ln "$WORK/large/file_$i" \
       "$WORK/large/link_$i"
done

run_case large_dataset \
    "$WORK/large" 102400 153600

echo "=== E3 Completed ==="
echo "Results: $CSV"
