#!/usr/bin/env bash
set -eu
export LC_ALL=C
umask 022

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MINISHELL="$REPO_ROOT/minishell"
[[ -x "$MINISHELL" ]] || { echo "FAIL: minishell not found" >&2; exit 1; }

T="$(mktemp -d)"
cleanup() { chmod -R u+rwX "$T" 2>/dev/null || true; rm -rf "$T"; }
trap cleanup EXIT
cd "$T"

PASS=0; FAIL=0
pass() { echo "PASS: $1"; PASS=$((PASS + 1)); }
fail() { echo "FAIL: $1"; FAIL=$((FAIL + 1)); }

cat > "$T/helper_oe.c" <<'CEOF'
#include <stdio.h>
int main(void) {
    fputs("OUT\n", stdout); fflush(stdout);
    fputs("ERR\n", stderr); fflush(stderr);
    return 0;
}
CEOF

cat > "$T/helper_fd.c" <<'CEOF'
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    int fd = atoi(argv[1]);
    ssize_t n = write(fd, argv[2], strlen(argv[2]));
    return (n == (ssize_t)strlen(argv[2])) ? 0 : 1;
}
CEOF

gcc -std=c11 -Wall -Wextra -Wpedantic "$T/helper_oe.c" -o "$T/helper_oe"
gcc -std=c11 -Wall -Wextra -Wpedantic "$T/helper_fd.c" -o "$T/helper_fd"

# 1. External command + waitpid
O1=$(printf 'sh -c "sleep 0.1; echo first"\necho second\n' | "$MINISHELL" 2>"$T/e1")
[[ "$O1" == $'first\nsecond' && ! -s "$T/e1" ]] && pass "1. External command and waitpid" || fail "1. External command"

# 2. The old tail must disappear before the append.
printf 'stale data longer than the final output\n' > out.txt
printf 'echo test > "%s/out.txt"\necho more >> "%s/out.txt"\n' "$T" "$T" | "$MINISHELL" >"$T/o2" 2>"$T/e2"
cmp -s out.txt <(printf 'test\nmore\n') && [[ ! -s o2 && ! -s e2 ]] && pass "2. Output > and append >>" || fail "2. > and >>"

# 3. < input
printf 'line1\nline2\n' > "$T/in.txt"
O3=$(printf 'cat < "%s/in.txt"\n' "$T" | "$MINISHELL" 2>"$T/e3")
[[ "$O3" == $'line1\nline2' && ! -s "$T/e3" ]] && pass "3. Input redirection <" || fail "3. Input <"

# 4. 2> stderr
O4=$(printf '"%s/helper_oe" 2> "%s/err4.txt"\n' "$T" "$T" | "$MINISHELL" 2>"$T/e4")
[[ "$O4" == "OUT" && "$(cat "$T/err4.txt")" == "ERR" && ! -s "$T/e4" ]] && pass "4. Stderr redirection 2>" || fail "4. 2>"

# 5. > out.txt 2>&1
printf '"%s/helper_oe" > "%s/ord1.txt" 2>&1\n' "$T" "$T" | "$MINISHELL" >"$T/o5" 2>"$T/e5"
[[ "$(cat "$T/ord1.txt")" == $'OUT\nERR' && ! -s "$T/o5" && ! -s "$T/e5" ]] && pass "5. Order: > out 2>&1" || fail "5. > out 2>&1"

# 6. 2>&1 > out.txt
printf '"%s/helper_oe" 2>&1 > "%s/ord2.txt"\n' "$T" "$T" | "$MINISHELL" >"$T/o6" 2>"$T/e6"
[[ "$(cat "$T/ord2.txt")" == "OUT" && "$(cat "$T/o6")" == "ERR" && ! -s "$T/e6" ]] && pass "6. Order: 2>&1 > out" || fail "6. 2>&1 > out"

# 7. 3> and 9>
printf '"%s/helper_fd" 3 "FD3" 3> "%s/f3"\n"%s/helper_fd" 9 "FD9" 9> "%s/f9"\n' "$T" "$T" "$T" "$T" | "$MINISHELL" >"$T/o7" 2>"$T/e7"
[[ "$(cat "$T/f3")" == "FD3" && "$(cat "$T/f9")" == "FD9" && ! -s "$T/e7" ]] && pass "7. Custom FD 3> and 9>" || fail "7. 3> and 9>"

# 8. Empty lines and single/double quotes
O8=$(printf '\n   \t\necho "a > b" '\''c < d 2>&1'\''\n' | "$MINISHELL" 2>"$T/e8")
[[ "$O8" == "a > b c < d 2>&1" && ! -s "$T/e8" ]] && pass "8. Empty lines and quotes" || fail "8. Quotes"

# 9. Adjacent operators
printf 'echo adj>"%s/adj"\ncat<"%s/adj"\n' "$T" "$T" | "$MINISHELL" >"$T/o9" 2>"$T/e9"
[[ "$(cat "$T/o9")" == "adj" && ! -s "$T/e9" ]] && pass "9. Adjacent operators" || fail "9. Adjacent"

# Verify successful parent redirection and restoration of both streams.
if printf 'myumask 027 > mask.log 2>&1\necho alive > created\n./helper_oe\n' |
    "$MINISHELL" >out 2>err &&
    cmp -s mask.log <(printf 'Old mask: 022\nNew mask: 027\n') &&
    [[ $(stat -c %a created) == 640 && $(cat created) == alive ]] &&
    [[ $(cat out) == OUT && $(cat err) == ERR ]]; then
    pass "Parent mask persistence and stdout/stderr restoration"
else
    fail "Parent mask persistence and stdout/stderr restoration"
fi

# Each failure needs its own diagnostic AND a successful next command.
# Close FD 9 explicitly even when the test runner supplied one.
expect_recovery() {
    local name=$1 input=$2 diagnostic=$3
    if printf '%s\necho still_alive\n' "$input" |
        "$MINISHELL" 9>&- >out 2>err &&
        cmp -s out <(printf 'still_alive\n') &&
        grep -Fq -- "$diagnostic" err; then
        pass "$name"
    else
        fail "$name"
        cat err >&2
    fi
}

touch noread noexec
chmod 000 noread
chmod 644 noexec
expect_recovery "Unclosed quote" 'echo "unclosed' 'unclosed quote'
expect_recovery "Missing target" 'echo x >' 'missing redirection target'
expect_recovery "Missing command" '> only_redir' 'missing command'
expect_recovery "Out-of-range FD" 'echo x 999999999999>y' 'invalid file descriptor'
expect_recovery "Invalid duplication" 'echo x 2>&x' "invalid file descriptor after"
expect_recovery "Missing executable" './no_such_cmd' './no_such_cmd: No such file or directory'
expect_recovery "Execution denied" './noexec' './noexec: Permission denied'
expect_recovery "Missing input" 'cat < missing' 'missing: No such file or directory'
expect_recovery "Input denied" 'cat < noread' 'noread: Permission denied'
expect_recovery "Closed source FD" 'echo dup 2>&9' 'dup2: Bad file descriptor'
expect_recovery "Invalid mask" 'myumask 999' 'invalid octal mask'
expect_recovery "Built-in output failure" 'myls -F . > /dev/full' 'stdout: No space left on device'
expect_recovery "Parent output failure" 'myumask 027 > /dev/full' 'stdout: No space left on device'

# A later failed redirection must undo the earlier ones without running myumask.
if printf 'myumask 077 9> fd9 > redirected > missing/out\necho ok > after\nsh -c "test ! -e /proc/self/fd/9 && echo closed"\n' |
    "$MINISHELL" 9>&- >out 2>err &&
    [[ -f fd9 && ! -s fd9 && -f redirected && ! -s redirected ]] &&
    [[ $(cat out) == closed && $(cat after) == ok && $(stat -c %a after) == 644 ]] &&
    grep -Fq 'missing/out: No such file or directory' err; then
    pass "Failed parent redirection restores FD 9, stdout and mask"
else
    fail "Failed parent redirection restores FD 9, stdout and mask"
fi

echo "Summary: $PASS passed, $FAIL failed"
[[ "$FAIL" -eq 0 ]]
