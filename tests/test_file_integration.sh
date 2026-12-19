#!/usr/bin/env bash
# Run the actual shell, with a known inherited mask and a private fixture.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
fail() { echo "FAIL: $*" >&2; exit 1; }
umask 022
printf 'A\000B\377C\n' > source.bin
cat > commands <<'COMMANDS'
myumask 027 > mask.log 2>&1
echo alive
echo first > first.txt
echo second > second.txt
myumask 077 > mask2.log
echo private > private.txt
myumask 022 > restored.log
echo restored > normal.txt
mylink source.bin hard.bin
mysymlink source.bin sym.bin
myreadlink sym.bin > link.txt
mychmod 0600 hard.bin
COMMANDS
for method in A B C D; do
    sizes=(1)
    if [[ $method == B || $method == D ]]; then
        sizes=(128 1024 8192 65536)
    fi
    for size in "${sizes[@]}"; do
        echo "mycat_bench source.bin copy-$method-$size $method $size" >> commands
    done
done
"$root/minishell" <commands >out 2>err
if [[ -s err ]]; then cat err >&2; fail "unexpected shell diagnostics"; fi
[[ $(cat out) == alive ]] || fail "parent stdout restoration"
for pair in first.txt:640 second.txt:640 private.txt:600 normal.txt:644; do
    [[ $(stat -c %a "${pair%:*}") == "${pair#*:}" ]] || fail "mask persistence $pair"
done
echo 'PASS: persistent masks 027, 077, 022 and parent stdout restoration'
[[ -f hard.bin && ! -L hard.bin && source.bin -ef hard.bin ]] || fail "hard link"
[[ -L sym.bin && $(readlink sym.bin) == source.bin && $(cat link.txt) == source.bin ]] || fail "symlink"
[[ $(stat -c %a source.bin) == 600 ]] || fail "chmod through hard link"
printf 'myunlink hard.bin\n' | "$root/minishell" >out 2>err
[[ ! -e hard.bin && ! -L hard.bin && -f source.bin && ! -s err ]] || fail "unlink"
echo 'PASS: link, symlink, readlink, chmod and unlink through minishell'
printf 'A\000B\377C\n' > expected
cmp expected source.bin || fail "source changed"
for name in A-1 B-128 B-1024 B-8192 B-65536 C-1 D-128 D-1024 D-8192 D-65536; do
    cmp expected "copy-$name" || fail "copy $name"
done
echo 'PASS: ten binary copies through minishell'
