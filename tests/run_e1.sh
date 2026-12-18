#!/usr/bin/env bash
set -eu -o pipefail

failed=0

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MINISHELL="$REPO_ROOT/minishell"
[[ -x "$MINISHELL" ]] || { echo "FAIL: minishell not found" >&2; exit 1; }

T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT

cat > "$T/e1_helper.c" <<'CEOF'
#include <stdio.h>
int main(void) {
    fputs("OUT\n", stdout);
    fflush(stdout);
    fputs("ERR\n", stderr);
    fflush(stderr);
    return 0;
}
CEOF

cat > "$T/e1_fd.c" <<'CEOF'
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    int fd = atoi(argv[1]);
    return (write(fd, argv[2], strlen(argv[2])) == (ssize_t)strlen(argv[2])) ? 0 : 1;
}
CEOF

gcc -std=c11 -Wall -Wextra -Wpedantic "$T/e1_helper.c" -o "$T/e1_helper"
gcc -std=c11 -Wall -Wextra -Wpedantic "$T/e1_fd.c" -o "$T/e1_fd"

echo "=== ENVIRONMENT ==="
uname -srmo
gcc --version | sed -n '1p'
df -T "$T" | tail -n 1 | awk '{print "FS=" $2}'

fmt() {
    local f="$1"
    if [[ ! -f "$f" || ! -s "$f" ]]; then
        printf "(empty)"
    else
        tr '\n' ' ' < "$f" | sed 's/ $//'
    fi
}

run_case() {
    local label="$1" cmd="$2" out_file="$3"
    local exp_out="$4" exp_err="$5" exp_file="$6"

    rm -f "$out_file" "$T/stdout" "$T/stderr"

    local rc=0

    printf '%s\n' "$cmd" | "$MINISHELL" \
        >"$T/stdout" 2>"$T/stderr" || rc=$?

    local got_out got_err got_file status="FAIL"

    got_out="$(fmt "$T/stdout")"
    got_err="$(fmt "$T/stderr")"
    got_file="$(fmt "$out_file")"

    if [[ "$rc" -eq 0 &&
          -f "$out_file" &&
          "$got_out" == "$exp_out" &&
          "$got_err" == "$exp_err" &&
          "$got_file" == "$exp_file" ]]; then

        status="PASS"
    else
        failed=1
    fi

    printf '%s | %s | %s | %s | %s | %s | %s\n' \
        "$label" "$exp_out" "$exp_err" \
        "$got_out" "$got_err" "$got_file" "$status"
}

echo "=== E1 RESULTS ==="
echo "Command | Expected stdout | Expected stderr | Actual stdout | Actual stderr | File content | Status"
run_case "helper > out.txt"             "\"$T/e1_helper\" > \"$T/f1.txt\""           "$T/f1.txt" "(empty)" "ERR"     "OUT"
run_case "helper 2> err.txt"            "\"$T/e1_helper\" 2> \"$T/f2.txt\""          "$T/f2.txt" "OUT"     "(empty)" "ERR"
run_case "helper > out.txt 2>&1"        "\"$T/e1_helper\" > \"$T/f3.txt\" 2>&1"      "$T/f3.txt" "(empty)" "(empty)" "OUT ERR"
run_case "helper 2>&1 > out.txt"        "\"$T/e1_helper\" 2>&1 > \"$T/f4.txt\""      "$T/f4.txt" "ERR"     "(empty)" "OUT"
run_case "helper_fd 3 FD3 3> fd3.txt"   "\"$T/e1_fd\" 3 FD3 3> \"$T/f5.txt\""        "$T/f5.txt" "(empty)" "(empty)" "FD3"
run_case "helper_fd 9 FD9 9> fd9.txt"   "\"$T/e1_fd\" 9 FD9 9> \"$T/f6.txt\""        "$T/f6.txt" "(empty)" "(empty)" "FD9"
# Return a nonzero exit status if any experiment failed.
exit "$failed"
