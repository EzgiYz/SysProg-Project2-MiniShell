
#!/usr/bin/env bash

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

TEST_DIR=$(mktemp -d)
trap 'rm -rf -- "$TEST_DIR"' EXIT

PASSED=0
FAILED=0

pass() {
    echo "PASS: $1"
    PASSED=$((PASSED + 1))
}

fail() {
    echo "FAIL: $1"
    FAILED=$((FAILED + 1))
}

expect_failure() {
    local name="$1"
    shift

    local status=0
    "$@" >"$TEST_DIR/stdout.log" \
         2>"$TEST_DIR/stderr.log" || status=$?

    if [[ "$status" -eq 1 && -s "$TEST_DIR/stderr.log" ]]; then
        pass "$name"
    else
        fail "$name"
    fi
}

mkdir -p build

# Compile the standalone benchmark driver.
gcc -std=c11 \
    -D_POSIX_C_SOURCE=200809L \
    -Wall -Wextra -Wpedantic -g \
    -Iinclude \
    tests/benchmark_driver.c src/benchmark.c \
    -o build/benchmark_driver

DRIVER="$ROOT_DIR/build/benchmark_driver"
SOURCE="$TEST_DIR/source.bin"
BACKUP="$TEST_DIR/backup.bin"
TARGET="$TEST_DIR/target.bin"

# Generate binary test data.
dd if=/dev/urandom of="$SOURCE" \
    bs=1024 count=64 status=none

printf '\x00\xff' >> "$SOURCE"

cp "$SOURCE" "$BACKUP"

echo "=== Benchmark Tests ==="

# Test all ten benchmark configurations.
for method in A B C D; do

    if [[ "$method" == A || "$method" == C ]]; then
        sizes=(1)
    else
        sizes=(128 1024 8192 65536)
    fi

    for size in "${sizes[@]}"; do

        # Create a larger existing target to test truncation.
        truncate -s 131072 "$TARGET"

        if "$DRIVER" "$SOURCE" "$TARGET" "$method" "$size" &&
           cmp -s "$SOURCE" "$TARGET" &&
           [[ "$(stat -c '%s' "$SOURCE")" == \
              "$(stat -c '%s' "$TARGET")" ]]; then

            pass "Method $method, buffer $size"
        else
            fail "Method $method, buffer $size"
        fi

    done
done

echo
echo "=== Error and Safety Tests ==="

expect_failure "Reject invalid method" \
    "$DRIVER" "$SOURCE" "$TARGET" X 8192

expect_failure "Reject unsupported buffer" \
    "$DRIVER" "$SOURCE" "$TARGET" B 512

expect_failure "Reject zero buffer" \
    "$DRIVER" "$SOURCE" "$TARGET" D 0

expect_failure "Reject negative buffer" \
    "$DRIVER" "$SOURCE" "$TARGET" B -128

expect_failure "Reject nonnumeric buffer" \
    "$DRIVER" "$SOURCE" "$TARGET" B abc

expect_failure "Reject missing source" \
    "$DRIVER" "$TEST_DIR/missing.bin" "$TARGET" B 8192

expect_failure "Reject missing arguments" \
    "$DRIVER"

expect_failure "Reject identical source and target" \
    "$DRIVER" "$SOURCE" "$SOURCE" B 8192

if cmp -s "$SOURCE" "$BACKUP"; then
    pass "Source preserved after identical path rejection"
else
    fail "Source preserved after identical path rejection"
fi

# Hard link alias test.
ln "$SOURCE" "$TEST_DIR/alias.bin"

expect_failure "Reject hard link alias" \
    "$DRIVER" "$SOURCE" "$TEST_DIR/alias.bin" D 8192

if cmp -s "$SOURCE" "$BACKUP"; then
    pass "Source preserved after hard link rejection"
else
    fail "Source preserved after hard link rejection"
fi

# Symbolic link alias test.
ln -s source.bin "$TEST_DIR/symlink.bin"

expect_failure "Reject symbolic link alias" \
    "$DRIVER" "$SOURCE" "$TEST_DIR/symlink.bin" B 8192

if cmp -s "$SOURCE" "$BACKUP"; then
    pass "Source preserved after symbolic link rejection"
else
    fail "Source preserved after symbolic link rejection"
fi

# Empty file tests.
touch "$TEST_DIR/empty.bin"

for method in A B C D; do

    if [[ "$method" == A || "$method" == C ]]; then
        size=1
    else
        size=8192
    fi

    if "$DRIVER" "$TEST_DIR/empty.bin" "$TARGET" \
        "$method" "$size" &&
        [[ ! -s "$TARGET" ]] &&
        cmp -s "$TEST_DIR/empty.bin" "$TARGET"; then

        pass "Empty file, method $method"
    else
        fail "Empty file, method $method"
    fi

done

echo
echo "=== Benchmark Test Summary ==="
echo "Passed: $PASSED"
echo "Failed: $FAILED"
echo "Total:  $((PASSED + FAILED))"

if [[ "$FAILED" -ne 0 ]]; then
    exit 1
fi

exit 0
