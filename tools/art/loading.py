#!/usr/bin/env python3
"""Paints the loading screen: art/loading/screen.png.

The original has two colours in a cell and shades with dots. Here the dots are a shade, and each
part of the picture has a material: the parts are the boxes in PARTS, and the colours of a cell say
what is in it. Nothing in here has a shape of the original.
"""
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'map'))
from orig import MEM  # noqa: E402
from tiles import NEXT, NEAR, save, shift  # noqa: E402

# Eight shades each, from dark to light.
RAMPS = {
    'skin': [(0, 0, 0), (2, 1, 0), (3, 1, 0), (4, 2, 1), (5, 3, 1), (6, 4, 2), (7, 5, 3), (7, 6, 5)],
    'uniform': [(0, 0, 0), (0, 1, 0), (1, 2, 0), (1, 3, 0), (2, 4, 1), (3, 5, 2), (5, 6, 3), (6, 7, 5)],
    'peak': [(0, 0, 0), (0, 0, 1), (1, 1, 2), (2, 2, 3), (3, 3, 5), (5, 5, 6), (6, 6, 7), (7, 7, 7)],
    'gold': [(1, 0, 0), (2, 1, 0), (4, 2, 0), (5, 3, 0), (6, 4, 0), (7, 5, 1), (7, 6, 2), (7, 7, 5)],
    'title': [(1, 0, 0), (2, 0, 0), (3, 0, 0), (4, 0, 0), (5, 0, 0), (6, 1, 0), (7, 2, 1), (7, 4, 3)],
    'mekon': [(0, 0, 0), (0, 1, 0), (0, 2, 0), (1, 3, 0), (2, 5, 1), (3, 6, 1), (5, 7, 3), (7, 7, 5)],
    'shirt': [(0, 0, 1), (1, 1, 2), (1, 2, 3), (2, 3, 4), (3, 4, 5), (4, 5, 6), (6, 6, 7), (7, 7, 7)],
    'rack': [(0, 0, 0), (0, 0, 1), (0, 0, 2), (0, 1, 3), (0, 1, 4), (1, 2, 5), (2, 4, 6), (4, 6, 7)],
    'shade': [(0, 0, 0), (0, 0, 1), (1, 0, 1), (1, 1, 2), (2, 1, 2), (3, 2, 3), (4, 3, 3), (5, 4, 4)],
    'lamp': [(1, 0, 0), (3, 0, 0), (5, 0, 0), (7, 0, 0), (7, 2, 1), (7, 4, 2), (7, 6, 4), (7, 7, 7)],
    'frame': [(1, 1, 2), (2, 2, 3), (3, 3, 4), (4, 4, 5), (5, 5, 6), (6, 6, 7), (7, 7, 7), (7, 7, 7)],
}
AT = {name: 8 * n for n, name in enumerate(RAMPS)}


def colours():
    p = [(0, 0, 0)] * 256
    for name, at in AT.items():
        p[at:at + 8] = RAMPS[name]
    p[227] = (7, 0, 7)
    return p


def screen():
    """The pixels, and the ink and the paper of each."""
    v, ink, paper = (np.zeros((192, 256), int) for _ in range(3))
    for y in range(192):
        for x in range(32):
            b = MEM[0x4000 + ((y & 192) << 5 | (y & 7) << 8 | (y & 56) << 2 | x)]
            a = MEM[0x5800 + (y >> 3) * 32 + x]
            v[y, x * 8:x * 8 + 8] = [b >> (7 - n) & 1 for n in range(8)]
            ink[y, x * 8:x * 8 + 8] = a & 7
            paper[y, x * 8:x * 8 + 8] = a >> 3 & 7
    return v, ink, paper


# How bright a colour of the Spectrum is, from 0 to 1.
LIGHT = [0, 0.3, 0.45, 0.6, 0.62, 0.75, 0.9, 1]


def part(y, x, ink, paper):
    """The material of a pixel."""
    c = {ink, paper}
    if y < 41 and x < 178:
        return 'gold' if 6 in c else 'title'
    if x < 8 or y < 6 or y > 184 or x >= 248 or 113 <= x <= 119:
        return 'frame'
    if x < 116:                             # Dan
        if y < 72 and (4 in c or (y < 60 and 6 not in c)):
            return 'uniform'
        if y < 74 and 7 in c and 6 not in c and x > 56:
            return 'peak'
        if y < 60 and 6 in c:
            return 'gold'
        if 2 in c and y > 130:
            return 'lamp'
        if 4 in c:
            return 'uniform'
        if y > 150 and 6 in c:
            return 'uniform' if x < 30 else 'gold'
        return 'skin'
    if 2 in c or 3 in c and y < 110:
        return 'lamp'
    if 4 in c:
        return 'mekon'
    if y > 120 and (7 in c or 5 in c or 3 in c):
        return 'shirt'
    if 5 in c and y < 100:
        return 'lamp'
    return 'rack'


def main():
    v, ink, paper = screen()
    light = np.where(v == 1, np.take(LIGHT, ink), np.take(LIGHT, paper))
    alone = np.ones(v.shape, bool)
    for d in NEXT:
        alone &= shift(v, *d, fill=9) != v
    dots = alone & (sum(shift(alone.astype(int), *d) for d in NEAR) >= 2)
    area = dots.copy()
    for d in NEXT:
        area |= shift(dots.astype(int), *d).astype(bool)
    for d in ((0, 1), (1, 0)):              # lines of one pixel side by side
        def at(n):
            return shift(v, d[0] * n, d[1] * n, 9)
        run = (at(1) != v) & (at(-1) != v) & (at(2) == v) & (at(-2) == v) & (at(1) < 2) & (at(-1) < 2)
        for n in (-1, 0, 1):
            area |= shift(run.astype(int), d[0] * n, d[1] * n).astype(bool)
    total = np.zeros(v.shape)
    for y in range(-1, 3):
        for x in range(-1, 3):
            total += shift(light, y, x)
    mean = total / 16
    level = np.where(area, mean, light)
    # Steps of a shade that is wide get a step between them.
    wide = sum(shift(level, y, x) for y in range(-2, 3) for x in range(-2, 3)) / 25
    edge = np.abs(level - wide) > 0.28
    level = np.where(edge, level, (level + wide) / 2)
    out = np.zeros(v.shape, int)
    for y in range(192):
        for x in range(256):
            p = part(y, x, ink[y, x], paper[y, x])
            top = {'gold': 7.4, 'title': 9, 'mekon': 9, 'uniform': 8, 'rack': 14, 'lamp': 8, 'peak': 7, 'frame': 6}.get(p, 7)
            n = int(round(level[y, x] * top))
            if p == 'title':
                n = 4 - y // 14 if level[y, x] > 0.2 else 0
            elif p == 'gold' and y < 41:
                n = (7 - (y - 6) // 6 if y < 30 else 6 - (y - 30) // 4) if v[y, x] == (ink[y, x] == 6) else 4 - y // 14
                if v[y, x] != (ink[y, x] == 6):
                    p = 'title'
                    n = max(1, n) if light[y, x] > 0.2 else 0
            out[y, x] = AT[p] + max(0, min(7, n))
            if level[y, x] < 0.04:
                out[y, x] = 0
    save('loading/screen', out, colours())


if __name__ == '__main__':
    main()
