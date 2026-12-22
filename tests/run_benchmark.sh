
#!/usr/bin/env bash

set -euo pipefail
export LC_ALL=C

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

TEST_DIR=$(mktemp -d)
trap 'rm -rf -- "$TEST_DIR"' EXIT

mkdir -p build doc/experiments

CSV="$ROOT_DIR/doc/experiments/E4_results.csv"
ENV_FILE="$ROOT_DIR/doc/experiments/E4_environment.txt"

SOURCE="$TEST_DIR/source.bin"
TIME_FILE="$TEST_DIR/time.txt"

RUNS=3
TOTAL=30
CURRENT=0

# Check the required timing tool.
if [[ ! -x /usr/bin/time ]]; then
    echo "ERROR: GNU time is not installed." >&2
    exit 1
fi

# Compile the benchmark driver.
gcc -std=c11 \
    -D_POSIX_C_SOURCE=200809L \
    -Wall -Wextra -Wpedantic -g \
    -Iinclude \
    tests/benchmark_driver.c src/benchmark.c \
    -o build/benchmark_driver

DRIVER="$ROOT_DIR/build/benchmark_driver"

# Generate a 20 MiB binary source file.
echo "Generating 20 MiB source file..."

dd if=/dev/urandom of="$SOURCE" \
    bs=1M count=20 status=none

SOURCE_BYTES=$(stat -c '%s' "$SOURCE")

echo "Source size: $SOURCE_BYTES bytes"

# Record the experimental environment.
{
    echo "=== E4 Benchmark Environment ==="
    echo "Date: $(date -Iseconds)"
    echo
    echo "=== Operating System ==="
    uname -a
    cat /etc/os-release
    echo
    echo "=== CPU Information ==="
    lscpu
    echo
    echo "=== Memory Information ==="
    free -h
    echo
    echo "=== File System ==="
    df -T "$TEST_DIR"
    echo
    echo "=== Compiler ==="
    gcc --version
    echo
    echo "Compiler flags: -std=c11 -Wall -Wextra -Wpedantic -g"
    echo "Optimization: default (no explicit -O flag)"
    echo "Source size: $SOURCE_BYTES bytes"
    echo "Runs per configuration: $RUNS"
    echo "Cache policy: normal OS caching; no cache flushing"
    echo "Execution order: A, B, C, D; ascending buffer sizes"
    echo "Timing includes process startup, copying and closing"
    echo "Content verification is outside the timed region"
} > "$ENV_FILE"

# Initialize the CSV output.
echo "method,buffer_bytes,run,real_s,user_s,sys_s,source_bytes,target_bytes,content_ok" > "$CSV"

echo
echo "=== E4 I/O Benchmark ==="

for method in A B C D; do

    if [[ "$method" == A || "$method" == C ]]; then
        sizes=(1)
    else
        sizes=(128 1024 8192 65536)
    fi

    for size in "${sizes[@]}"; do

        TARGET="$TEST_DIR/target_${method}_${size}.bin"

        for ((run=1; run<=RUNS; run++)); do

            CURRENT=$((CURRENT + 1))

            rm -f -- "$TARGET" "$TIME_FILE"

            echo "[$CURRENT/$TOTAL] Method $method | Buffer $size | Run $run"

            # Measure only the benchmark execution.
            if ! /usr/bin/time \
                -f '%e,%U,%S' \
                -o "$TIME_FILE" \
                "$DRIVER" "$SOURCE" "$TARGET" "$method" "$size"; then

                echo "ERROR: Benchmark execution failed." >&2
                exit 1
            fi

            IFS=',' read -r real user sys < "$TIME_FILE"

            # Verify the output outside the timed region.
            TARGET_BYTES=$(stat -c '%s' "$TARGET")

            if [[ "$SOURCE_BYTES" == "$TARGET_BYTES" ]] &&
               cmp -s "$SOURCE" "$TARGET"; then
                CONTENT_OK=1
            else
                CONTENT_OK=0
            fi

            printf '%s,%s,%s,%s,%s,%s,%s,%s,%s\n' \
                "$method" "$size" "$run" \
                "$real" "$user" "$sys" \
                "$SOURCE_BYTES" "$TARGET_BYTES" \
                "$CONTENT_OK" >> "$CSV"

            echo "    Real: ${real}s | User: ${user}s | Sys: ${sys}s"

            if [[ "$CONTENT_OK" -eq 1 ]]; then
                echo "    Content verification: PASS"
            else
                echo "    Content verification: FAIL" >&2
                exit 1
            fi

        done

    done

done

echo
echo "=== Benchmark Completed ==="
echo "Total measurements: $CURRENT"
echo "CSV results: $CSV"
echo "Environment: $ENV_FILE"
echo "All content verification checks passed."
