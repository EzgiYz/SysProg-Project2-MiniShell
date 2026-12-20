#!/usr/bin/env bash
# Optional Linux Memcheck regression test. No external command succeeds,
# so each fork must end in a child summary, even on execvp failure.
set -euo pipefail
export LC_ALL=C
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
[[ -x "$root/minishell" ]] || { echo 'Build minishell first.' >&2; exit 1; }
command -v valgrind >/dev/null || { echo 'Valgrind is required.' >&2; exit 1; }
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
mkdir tree
printf abc > tree/a
# Pipe input so the parent and children never share a seekable command file.
status=0
cat <<'COMMANDS' | valgrind --tool=memcheck --leak-check=full --show-leak-kinds=all \
    --track-origins=yes --error-exitcode=97 --log-file=vg-%p.log \
    "$root/minishell" >out 2>err || status=$?
myls -F tree > listing
mydu missing
myls -F tree > missing/out
./missing-command
myls -F tree > /dev/full
mydu tree
exit
COMMANDS
fail() {
    echo "FAIL: $1" >&2
    cat err vg-*.log >&2
    exit 1
}
[[ $status == 0 ]] || fail "Valgrind exited with $status"
[[ $(cat listing) == a ]] && grep -Fxq 'Total bytes: 3' out || fail 'built-in output'
for diagnostic in 'mydu: missing:' 'missing/out:' './missing-command:' 'stdout: No space left on device'; do
    grep -Fq "$diagnostic" err || fail "missing diagnostic $diagnostic"
done
shopt -s nullglob
logs=(vg-*.log)
[[ ${#logs[@]} == 7 ]] || fail "expected 7 logs, found ${#logs[@]}"
# The parent does not propagate all child exit codes. Inspect every PID.
for log in "${logs[@]}"; do
    grep -Fq 'in use at exit: 0 bytes in 0 blocks' "$log" || fail "heap in $log"
    grep -Fq 'ERROR SUMMARY: 0 errors' "$log" || fail "Memcheck in $log"
done
echo 'PASS: 1 parent and 6 children, zero heap bytes at exit and zero Memcheck errors'
