#!/usr/bin/env bash
# Independent Linux probe. Run with bash scripts/check_io.sh > /tmp/io.csv
# Output goes to stdout. The recorded E4 dataset is never overwritten.
set -euo pipefail
export LC_ALL=C
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
gcc -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -Werror -g -O0 \
    -Iinclude tests/io_probe.c src/benchmark.c -o "$work/probe"
python3 - "$work/probe" <<'PY'
import csv, filecmp, os, shutil, sys, subprocess, tempfile
from pathlib import Path
if shutil.disk_usage('/dev/shm').free < 1100 * 1024**2:
    sys.exit('At least 1100 MiB free in /dev/shm is required.')
out = csv.writer(sys.stdout, lineterminator='\n')
out.writerow(['MiB','method','buffer_B','run','elapsed_ms','user_ms','system_ms','syscw','content_ok'])
with tempfile.TemporaryDirectory(dir='/dev/shm') as d:
    src = Path(d) / 'source'
    for size, configs in [(20, [('C',1), ('B',128), ('D',128)]),
                          (512, [(m,b) for m in 'BD' for b in (128,1024,8192,65536)])]:
        with src.open('wb') as fp:
            for _ in range(size):
                fp.write(os.urandom(1024**2))
        for run in range(1,4):
            for m,b in configs:
                dst = Path(d) / f'{m}-{b}-{run}'
                stats = subprocess.check_output([sys.argv[1],src,dst,m,str(b)],text=True).strip().split(',')
                if dst.stat().st_size != size*1024**2 or not filecmp.cmp(src,dst,shallow=False):
                    sys.exit('Copy mismatch')
                out.writerow([size,m,b,run,*stats,1])
                sys.stdout.flush()
                dst.unlink()
PY
