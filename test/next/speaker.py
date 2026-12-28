#!/usr/bin/env python3
"""The changes of the speaker for a shot on the Next, against the times of the original's loop."""
import os
import subprocess
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.join(HERE, '..', '..')
sys.path.insert(0, os.path.join(TOP, 'tools', 'map'))
from orig import MEM  # noqa: E402

SHOT = 0xC84A


def original(at):
    """Seconds between two changes of the speaker."""
    wait, tones, add, bits, shape = MEM[at:at + 5]
    out, level, t = [], 0, 0
    for _ in range(tones):
        for _ in range(bits):
            shape = (shape << 1 | shape >> 7) & 255
            t += 23
            if (shape >> 4 & 1) != level:
                level ^= 1
                out.append(t)
                t = 0
            t += 11 + 4 + 13 * (wait or 256) - 5 + 4 + 12 - 9 + 5
        wait = (wait + add) & 255
        t += 42
    return [x / 3.5e6 for x in out]


def main():
    r = subprocess.run([sys.executable, os.path.join(HERE, 'next.py'), 'speaker', '30'], stdout=subprocess.PIPE, text=True)
    print(r.stdout.split('\n')[0])
    with open(os.path.join(TOP, 'build', 'test', 'work', 'speaker', 'speaker.txt')) as f:
        times = [float(line.split()[0]) for line in f]
    want = original(SHOT)[1:]
    have = [b - a for a, b in zip(times, times[1:])][:len(want)]
    worst = max(abs(a - b) for a, b in zip(want, have))
    print('%d times, of %d; the sound has %.1f ms, the original %.1f ms; the worst difference is %.0f us'
          % (len(have), len(want), 1000 * sum(have), 1000 * sum(want), 1e6 * worst))
    return len(have) != len(want) or abs(sum(have) - sum(want)) > 0.02 * sum(want)


if __name__ == '__main__':
    sys.exit(main())
