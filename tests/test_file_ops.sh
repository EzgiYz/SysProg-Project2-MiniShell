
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

mkdir -p build

# Compile standalone test programs.
CFLAGS=(-std=c11 -D_POSIX_C_SOURCE=200809L
        -Wall -Wextra -Wpedantic -Iinclude)

gcc "${CFLAGS[@]}" \
    tests/file_ops_driver.c src/file_ops.c \
    -o build/file_ops_driver

gcc "${CFLAGS[@]}" \
    tests/test_unlink_fd.c \
    -o build/test_unlink_fd

gcc "${CFLAGS[@]}" \
    tests/test_umask.c src/file_ops.c \
    -o build/test_umask

DRIVER="$ROOT_DIR/build/file_ops_driver"

SOURCE="$TEST_DIR/source.txt"
HARD="$TEST_DIR/hard.txt"
SYM="$TEST_DIR/sym.txt"
DANGLING="$TEST_DIR/dangling.txt"

printf 'Hello MiniShell\n' > "$SOURCE"

echo "=== File Operations Tests ==="

# Test 1: Hard link
if "$DRIVER" mylink "$SOURCE" "$HARD" &&
   [[ "$(stat -c '%i' "$SOURCE")" == "$(stat -c '%i' "$HARD")" ]] &&
   [[ "$(stat -c '%h' "$SOURCE")" == "2" ]]; then
    pass "Hard link creation"
else
    fail "Hard link creation"
fi

# Test 2: Symbolic link
if "$DRIVER" mysymlink source.txt "$SYM" &&
   [[ -L "$SYM" ]] &&
   [[ "$(readlink "$SYM")" == "source.txt" ]]; then
    pass "Symbolic link creation"
else
    fail "Symbolic link creation"
fi

# Test 3: Read symbolic link
if [[ "$("$DRIVER" myreadlink "$SYM")" == "source.txt" ]]; then
    pass "Read symbolic link"
else
    fail "Read symbolic link"
fi

# Test 4: Change permissions
if "$DRIVER" mychmod 0640 "$SOURCE" &&
   [[ "$(stat -c '%a' "$SOURCE")" == "640" ]]; then
    pass "Change file permissions"
else
    fail "Change file permissions"
fi

# Test 5: Remove hard link
if "$DRIVER" myunlink "$HARD" &&
   [[ ! -e "$HARD" ]] &&
   [[ -f "$SOURCE" ]] &&
   [[ "$(stat -c '%h' "$SOURCE")" == "1" ]]; then
    pass "Unlink and link count"
else
    fail "Unlink and link count"
fi

# Test 6: Invalid chmod
if "$DRIVER" mychmod 0899 "$SOURCE" 2>/dev/null; then
    fail "Reject invalid chmod"
else
    pass "Reject invalid chmod"
fi

# Test 7: Invalid umask
if "$DRIVER" myumask 999 2>/dev/null; then
    fail "Reject invalid umask"
else
    pass "Reject invalid umask"
fi

# Test 8: Missing source
if "$DRIVER" mylink "$TEST_DIR/missing.txt" \
    "$TEST_DIR/new.txt" 2>/dev/null; then
    fail "Reject missing source"
else
    pass "Reject missing source"
fi

# Test 9: Existing target
if "$DRIVER" mylink "$SOURCE" "$SYM" 2>/dev/null; then
    fail "Reject existing target"
else
    pass "Reject existing target"
fi

# Test 10: Missing arguments
if "$DRIVER" mylink 2>/dev/null; then
    fail "Reject missing arguments"
else
    pass "Reject missing arguments"
fi

# Test 11: Dangling symbolic link
if "$DRIVER" mysymlink missing.txt "$DANGLING" &&
   [[ -L "$DANGLING" ]] &&
   [[ ! -e "$DANGLING" ]] &&
   [[ "$("$DRIVER" myreadlink "$DANGLING")" == "missing.txt" ]]; then
    pass "Dangling symbolic link"
else
    fail "Dangling symbolic link"
fi

# Test 12: Readlink on a regular file
if "$DRIVER" myreadlink "$SOURCE" 2>/dev/null; then
    fail "Reject readlink on regular file"
else
    pass "Reject readlink on regular file"
fi

# Test 13: Open file descriptor after unlink
if ./build/test_unlink_fd; then
    pass "Open file descriptor after unlink"
else
    fail "Open file descriptor after unlink"
fi

# Test 14: Umask persistence
if ./build/test_umask; then
    pass "Umask persistence"
else
    fail "Umask persistence"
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
