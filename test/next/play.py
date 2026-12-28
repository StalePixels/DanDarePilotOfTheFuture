#!/usr/bin/env python3
"""Plays on the Next with keys at random, and the same keys in the rules here.

    play.py [release|debug]
"""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.join(HERE, '..', '..')
OUT = os.path.join(TOP, 'build', 'test')
TAPE = os.path.join(TOP, 'original', 'DANDARE1.TAP')


def main():
    env = dict(os.environ, DANDARE_BUILD=sys.argv[1] if len(sys.argv) > 1 else 'release')
    exe = os.path.join(OUT, 'replay')
    os.makedirs(OUT, exist_ok=True)
    subprocess.run(['cc', '-O2', '-std=gnu99', '-w', '-DHOST', '-I' + os.path.join(TOP, 'src'), '-o', exe, os.path.join(HERE, 'replay.c'),
                    os.path.join(TOP, 'src/rules/rules.c'), os.path.join(TOP, 'src/game/state.c')], check=True)

    def one(seed):
        a = subprocess.run([sys.executable, os.path.join(HERE, 'next.py'), 'play', '92', 'seed=%d' % seed, 'stop=90'],
                           env=env, stdout=subprocess.PIPE, text=True)
        b = subprocess.run([exe, TAPE, os.path.join(OUT, 'work', 'play-seed%d-stop90' % seed, 'steps.bin')], stdout=subprocess.PIPE, text=True)
        return a.returncode or b.returncode, a.stdout.split('\n')[0] + '\n  ' + b.stdout.strip()
    with ThreadPoolExecutor(2) as pool:
        got = list(pool.map(one, (1, 2, 3, 4)))
    for bad, text in got:
        print('BAD  ' if bad else 'equal', text)
    return any(g[0] for g in got)


if __name__ == '__main__':
    sys.exit(main())
