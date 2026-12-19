#!/usr/bin/env bash
set -u

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MINISHELL="$REPO_ROOT/minishell"
[[ -x "$MINISHELL" ]] || { echo "FAIL: minishell not found" >&2; exit 1; }

T="$(mktemp -d)"
cleanup() { chmod -R u+rwX "$T" 2>/dev/null || true; rm -rf "$T"; }
trap cleanup EXIT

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

# 2. > and >>
printf 'echo test > "%s/out.txt"\necho more >> "%s/out.txt"\n' "$T" "$T" | "$MINISHELL" >"$T/o2" 2>"$T/e2"
[[ "$(cat "$T/out.txt")" == $'test\nmore' && ! -s "$T/e2" ]] && pass "2. Output > and append >>" || fail "2. > and >>"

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

# 10. Parent FD restore after myumask redirection
O10=$(printf 'myumask > "%s/umask_out" 2>&1\necho parent_fd_ok\n' "$T" | "$MINISHELL" 2>"$T/e10")
[[ "$O10" == "parent_fd_ok" && ! -s "$T/e10" ]] && pass "10. Parent FD restore on myumask redirection" || fail "10. Parent FD restore"

# 11. Error handling & shell survival
touch "$T/noread" "$T/noexec"
chmod 000 "$T/noread"; chmod 644 "$T/noexec"
O11=$(
    {
        echo 'echo "unclosed'
        echo 'echo x >'
        echo '> only_redir'
        echo 'echo x 9999999>y'
        echo 'no_such_cmd_xyz'
        echo "\"$T/noexec\""
        echo "cat < \"$T/missing\""
        echo "cat < \"$T/noread\""
        echo 'echo dup 2>&9'
        echo 'echo still_alive'
    } | "$MINISHELL" 2>"$T/e11"
)
[[ "$O11" == "still_alive" && -s "$T/e11" ]] && pass "11. Error handling and shell survival" || fail "11. Error handling"

echo "Summary: $PASS passed, $FAIL failed"
[[ "$FAIL" -eq 0 ]]
