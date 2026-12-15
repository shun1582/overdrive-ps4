#!/usr/bin/env python3
"""Reject unexpectedly large compiler-reported frames in worker/decoder code.

Usage: check_stack_usage.py <services.su> <image_decode.su>
These reports are emitted by the PS4 build's -fstack-usage flag. The limits
cover individual app frames, not external library calls or whole call chains.
"""
import sys
from pathlib import Path


def check(path, limit, require_worker=False):
    rows = []
    for line in Path(path).read_text().splitlines():
        name, size, kind = line.split('\t')
        rows.append((int(size), name))
        if kind != 'static' or int(size) > limit:
            raise SystemExit(f'Stack budget exceeded: {name}: {size} bytes ({kind})')
    if not rows:
        raise SystemExit(f'Empty stack report: {path}')
    if require_worker:
        worker = [size for size, name in rows if name.endswith(':_ZL6workerPv')]
        if len(worker) != 1:
            raise SystemExit('Worker is missing from stack report')
        print(f'Worker frame: {worker[0]} bytes (limit {limit})')
    print(f'{Path(path).name}: maximum frame {max(rows)[0]} bytes (limit {limit})')


if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    check(sys.argv[1], 4096, require_worker=True)
    check(sys.argv[2], 16384)
