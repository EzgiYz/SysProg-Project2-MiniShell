#!/usr/bin/env bash

set -euo pipefail

export LC_ALL=C

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

RESULTS="$ROOT/doc/experiments/results"

mkdir -p "$RESULTS"

WORK=$(mktemp -d)

trap 'rm -rf "$WORK"' EXIT

CSV="$RESULTS/E2_raw.csv"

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

echo "series,files,depth,repeat,expected_bytes,total_bytes,regular_files,directories,errors,elapsed_ms" > "$CSV"

create_fixture() {
    local target="$1"
    local files="$2"
    local depth="$3"

    mkdir -p "$target"

    local current="$target"

    local -a directories=()

    directories+=("$current")

    for ((d=1; d<depth; d++)); do
        current="$current/d"
        mkdir "$current"
        directories+=("$current")
    done

    for ((i=0; i<files; i++)); do
        local index=$((i % depth))

        truncate -s 1024 \
            "${directories[$index]}/file_$i.dat"
    done
}

read_stat() {
    local key="$1"
    local output="$2"

    printf '%s\n' "$output" |
        awk -F ': ' -v key="$key" '$1 == key {print $2}'
}

run_case() {
    local series="$1"
    local files="$2"
    local depth="$3"

    local target="$WORK/${series}_${files}_${depth}"

    echo
    echo "Series: $series"
    echo "Files: $files"
    echo "Depth: $depth"

    create_fixture "$target" "$files" "$depth"

    local expected=$((files * 1024))

    # Warm-up run before measurements.

    "$BIN" "$target" > /dev/null

    for ((r=1; r<=3; r++)); do
        local start
        local end
        local elapsed
        local output

        start=$(date +%s%N)

        output=$("$BIN" "$target")

        end=$(date +%s%N)

        elapsed=$(awk \
            -v ns="$((end - start))" \
            'BEGIN {printf "%.6f", ns / 1000000}')

        local total
        local regular
        local dirs
        local errors

        total=$(read_stat "Total bytes" "$output")
        regular=$(read_stat "Regular files" "$output")
        dirs=$(read_stat "Directories" "$output")
        errors=$(read_stat "Errors" "$output")

        if [[ "$total" != "$expected" ||
              "$regular" != "$files" ||
              "$dirs" != "$depth" ||
              "$errors" != "0" ]]; then

            echo "[FAIL] Invalid experiment result"
            printf '%s\n' "$output"

            exit 1
        fi

        echo "$series,$files,$depth,$r,$expected,$total,$regular,$dirs,$errors,$elapsed" >> "$CSV"

        printf '[PASS] Repeat %d: %s ms\n' \
            "$r" "$elapsed"
    done
}

echo "=== E2 Directory Traversal Experiment ==="

# Series A: vary file count, keep depth fixed.

run_case A 100 5
run_case A 1000 5
run_case A 5000 5

# Series B: vary depth, keep file count fixed.

run_case B 1000 1
run_case B 1000 5
run_case B 1000 20

echo
echo "=== E2 Completed ==="
echo "Results: $CSV"

