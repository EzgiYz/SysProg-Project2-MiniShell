#!/usr/bin/env bash
# Run from any directory with bash scripts/demo.sh [shell|directory|fileops|all].
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
bin="$root/minishell"
[[ -x "$bin" ]] || { echo "Run make first." >&2; exit 1; }
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
export LC_ALL=C
umask 022
demo_shell() {
    echo '--- Ezgi / E1: redirection order ---'
    "$bin" <<'INPUT'
sh -c 'echo OUT; echo ERR >&2' > both 2>&1
sh -c 'echo OUT; echo ERR >&2' 2>&1 > only
myumask 027 > mask
echo hello > created
echo alive
exit
INPUT
    for f in both only; do echo "$f"; cat "$f"; done
    stat -c '%a %n' created
    cmp both <(printf 'OUT\nERR\n')
    cmp only <(printf 'OUT\n')
    test "$(stat -c %a created)" = 640
}
demo_directory() {
    echo '--- Serranur / E2 and E3: traversal and hard links ---'
    mkdir -p tree/sub
    truncate -s 100 tree/a
    ln tree/a tree/b
    truncate -s 50 tree/sub/c
    ln -s . tree/loop
    chmod 755 tree/sub/c
    stat -c 'device=%d inode=%i links=%h %n' tree/a tree/b
    "$bin" <<'INPUT'
myls -F tree
myls -F tree/sub
mydu tree > tracked
mydu -n tree > untracked
exit
INPUT
    cat tracked untracked
    grep -Fxq 'Total bytes: 150' tracked
    grep -Fxq 'Total bytes: 250' untracked
}
demo_fileops() {
    echo '--- Ayberk / E4: file lifetime and binary copies ---'
    printf 'a\000b\377c' > source
    "$bin" <<'INPUT'
mylink source hard
mysymlink source soft
myreadlink soft
mychmod 0640 hard
myunlink hard
mycat_bench source a.bin A 1
mycat_bench source b.bin B 8192
mycat_bench source c.bin C 1
mycat_bench source d.bin D 8192
exit
INPUT
    test ! -e hard
    test "$(readlink soft)" = source
    test "$(stat -c %a source)" = 640
    for copy in a.bin b.bin c.bin d.bin; do
        cmp source "$copy"
        echo "PASS: $copy matches source"
    done
    gcc -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -Werror "$root/tests/test_unlink_fd.c" -o unlink_demo
    ./unlink_demo
    cat "$root/doc/experiments/E4_summary.csv"
}
case ${1:-all} in
    shell) demo_shell ;;
    directory) demo_directory ;;
    fileops) demo_fileops ;;
    all) demo_shell; demo_directory; demo_fileops ;;
    *) echo "Use shell, directory, fileops or all." >&2; exit 2 ;;
esac
echo "PASS: demo checks"
