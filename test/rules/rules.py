#!/usr/bin/env python3
"""The rules beside the original's own code: many games with keys at random.

    rules.py [PASSES [SEEDS]]
"""
import itertools
import os
import subprocess
import sys
from collections import Counter
from concurrent.futures import ThreadPoolExecutor

TOP = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
OUT = os.path.join(TOP, 'build', 'test')
TAPE = os.path.join(TOP, 'original', 'DANDARE1.TAP')


def main():
    passes = sys.argv[1] if len(sys.argv) > 1 else '4000'
    seeds = int(sys.argv[2]) if len(sys.argv) > 2 else 60
    os.makedirs(OUT, exist_ok=True)
    exe = os.path.join(OUT, 'compare')
    subprocess.run(['cc', '-O2', '-std=gnu99', '-w', '-DHOST', '-I' + os.path.join(TOP, 'src'), '-o', exe,
                    os.path.join(TOP, 'test/rules/compare.c'), os.path.join(TOP, 'src/rules/rules.c'), os.path.join(TOP, 'src/game/state.c')],
                   check=True, stderr=subprocess.DEVNULL)

    def one(case):
        try:
            r = subprocess.run([exe, TAPE, str(case[0]), passes, str(case[1])], stdout=subprocess.PIPE, text=True, timeout=50)
        except subprocess.TimeoutExpired:
            return case, 1, 'time'
        return case, r.returncode, r.stdout
    with ThreadPoolExecutor(max(1, (os.cpu_count() or 2) // 2)) as pool:
        got = list(pool.map(one, itertools.product(range(1, seeds + 1), (0, 1, 2, 3))))
    bad = [g for g in got if g[1]]
    for case, _, text in bad[:12]:
        print('seed %d mode %d:' % case, ' / '.join(text.split('\n')[:3]))
    ends = Counter('the clock ends' if 'clock' in g[2] else 'the way out' if 'way out' in g[2] else 'broken' if 'breaks' in g[2] else 'all passes' for g in got if not g[1])
    print('%d games, %d not equal, %s' % (len(got), len(bad), dict(ends)))
    return bool(bad)


if __name__ == '__main__':
    sys.exit(main())
