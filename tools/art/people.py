#!/usr/bin/env python3
"""Paints Dan, the Treens, the robots and the Mekon: art/people/*.png.

Each pixel gets a part of the body from its place: rows from the top of the head for the head,
and the lines in FRAMES for the rest. A part has five shades. Light comes from above and the
left. A dark line goes round everybody. Nothing in here has a shape of the original.
"""
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'map'))
import palette  # noqa: E402
import shapes  # noqa: E402
from tiles import save, shift, NEXT  # noqa: E402

CLEAR = 227
# picture: (belt, boots): rows. Boots also are what lies behind the back knee, left of the third.
DAN = {0x00: (19, 28, 5), 0x01: (18, 28, 3), 0x02: (19, 28, 5), 0x03: (18, 28, 3), 0x04: (18, 28, 3), 0x05: (20, 29, 0),
       0x07: (19, 28, 0), 0x08: (20, 29, 0), 0x09: (22, 30, 4), 0x0A: (17, 22, 0), 0x0C: (17, 22, 0),
       0x0D: (21, 29, 0), 0x0E: (18, 29, 0), 0x0F: (18, 29, 0)}
TREEN = {0x14: (17, 28, 4), 0x15: (17, 30, 0), 0x16: (17, 28, 4), 0x17: (17, 28, 4), 0x18: (18, 29, 4), 0x19: (19, 30, 0),
         0x1F: (13, 29, 0), 0x21: (22, 29, 9), 0x22: (17, 22, 0), 0x25: (21, 28, 0), 0x27: (20, 29, 0)}
MIRROR = {0x1A: 0x14, 0x1B: 0x15, 0x1C: 0x16, 0x1D: 0x17, 0x1E: 0x18, 0x20: 0x1F, 0x23: 0x21, 0x24: 0x22, 0x26: 0x25,
          0x29: 0x27, 0x2A: 0x28}
HITS = {0x06: 'flash', 0x0B: 'flash', 0x28: 'flash'}
ROBOTS = (0x31, 0x32, 0x33, 0x34)
MEKON = (0x2D, 0x2E, 0x2F)
FRONT_VIEW = (0x05, 0x0F, 0x19)     # the face looks at us


def pixels(n):
    w, h, data, _ = shapes.frame(n)
    return np.unpackbits(np.frombuffer(bytes(data), np.uint8).reshape(h, w), axis=1).astype(int)


def inside(v):
    """Holes and slits between lit pixels."""
    near = {}
    for d in NEXT:
        near[d] = np.maximum(shift(v, *d), shift(v, d[0] * 2, d[1] * 2))
    across = near[(0, -1)] & near[(0, 1)]
    down = near[(-1, 0)] & near[(1, 0)]
    count = sum(shift(v, y, x) for y in (-1, 0, 1) for x in (-1, 0, 1))
    return (v == 0) & (((across & down) == 1) | (count >= 5) | (((across | down) == 1) & (count >= 4)))


def gun_of(v):
    """(row, first column) of the barrel: the longest run of pixels."""
    best = (0, 0, 0)
    for y in range(v.shape[0]):
        x = 0
        while x < v.shape[1]:
            e = x
            while e < v.shape[1] and v[y, e]:
                e += 1
            if e - x > best[0]:
                best = (e - x, y, x)
            x = max(e, x + 1)
    return best[1:] if best[0] >= 10 else (None, None)


def body_part(n, v, who, y, x, top, right, gun, at):
    belt, boots, back = at
    dan = who == 'dan'
    row = y - top
    g, gx = gun
    if g is not None and x >= gx:
        if y in (g, g + 1) or (g < y < g + 5 and x >= gx + 5):
            return 'gun'
        if g < y < g + 5:
            return 'skin' if dan else 'treen'
    if dan:
        if row < 3:
            return 'gold' if row == 1 and x >= right - 1 and n not in FRONT_VIEW else 'uniform'
        if row == 3:
            return 'leather'
        if row < 10 and n not in FRONT_VIEW:
            return 'skin' if x >= right - 5 and row < 9 else 'hair' if row < 7 else 'uniform'
        if row < 7:
            return 'skin'
    elif row < 8:
        return 'treen'
    if n in (0x05, 0x0E, 0x0F, 0x19) and x >= 13 and y - top < 18 and x + (y - top) // 2 >= 21:
        return 'gun'
    if n in (0x07, 0x0C, 0x27) and row < 13 and abs(x - right) >= 0 and (x > right if n != 0x27 else x < 9):
        return 'skin' if dan else 'treen'
    if belt <= y <= belt + 1:
        return 'leather' if dan else 'gold'
    if y >= boots or (y > belt + 4 and x < back):
        return 'leather'
    return 'uniform' if dan else 'suit'


def person(n, who, at):
    v = pixels(n)
    rows = np.where(v.any(axis=1))[0]
    top = rows[0]
    right = np.where(v[top:top + 3].any(axis=0))[0][-1]
    gun = gun_of(v)
    holes = inside(v)
    parts = np.empty(v.shape, object)
    for y, x in zip(*np.where((v == 1) | holes)):
        parts[y, x] = body_part(n, v, who, y, x, top, right, gun, at)
    return shade(v, holes, parts)


def shade(v, holes, parts):
    out = np.full(v.shape, CLEAR)
    full = (v == 1) | holes
    h, w = v.shape
    for y in range(h):
        for x in range(w):
            if full[y, x]:
                p = parts[y, x]

                def same(dy, dx):
                    a, b = y + dy, x + dx
                    return 0 <= a < h and 0 <= b < w and v[a, b] == 1 and parts[a, b] == p
                if holes[y, x]:
                    n = 0
                else:
                    n = 2 + (not same(-1, 0)) - (not same(1, 0)) + (not same(0, -1) and same(0, 1)) - (not same(0, 1) and same(0, -1))
                out[y, x] = palette.PEOPLE_AT[p] + max(1 if not holes[y, x] else 0, min(4, n))
    around = np.zeros(v.shape, bool)
    for d in NEXT:
        around |= shift(full.astype(int), *d).astype(bool)
    out[around & ~full] = palette.OUTLINE
    return out


def hit(n):
    """The original turns a hit body inside out: we let it burn."""
    v = pixels(n)
    holes = np.zeros(v.shape, bool)
    outside = np.zeros(v.shape, bool)
    todo = [(y, x) for y in range(v.shape[0]) for x in range(v.shape[1])
            if (y in (0, v.shape[0] - 1) or x in (0, v.shape[1] - 1)) and not v[y, x]]
    while todo:
        y, x = todo.pop()
        if outside[y, x]:
            continue
        outside[y, x] = True
        todo += [(y + a, x + b) for a, b in NEXT if 0 <= y + a < v.shape[0] and 0 <= x + b < v.shape[1]
                 and not v[y + a, x + b] and not outside[y + a, x + b]]
    holes = ~outside & (v == 0)
    out = np.full(v.shape, CLEAR)
    at = palette.PEOPLE_AT['flash']
    out[v == 1] = at + 3
    out[holes] = at + 1
    return out


def robot(n):
    v = pixels(n)
    out = np.full(v.shape, CLEAR)
    ys, xs = np.where(v)
    # The ball without its spikes.
    cy, cx = 11.5 if n != 0x31 else 10.5, 8 + 0.5 if n in (0x31, 0x32) else 11.5
    cx = (xs.min() + xs.max()) / 2
    cy = (ys.min() + ys.max()) / 2
    metal, lamp, gold = palette.PEOPLE_AT['robot'], palette.PEOPLE_AT['mine'], palette.PEOPLE_AT['gold']
    for y in range(v.shape[0]):
        for x in range(v.shape[1]):
            d = np.hypot(y - cy, x - cx)
            if d <= 7.6:
                band = abs(y - cy) <= 2.0
                light = np.hypot(y - cy + 3, x - cx - 3)
                if band:
                    out[y, x] = lamp + 3 if v[y, x] else palette.OUTLINE
                else:
                    n5 = 4 if light < 2 else 3 if light < 4 else 2 if light < 7 else 1 if light < 10 else 0
                    out[y, x] = metal + n5
                if d > 6.9:
                    out[y, x] = metal
            elif v[y, x]:
                out[y, x] = gold + 2
    return out


def mekon(n):
    v = pixels(n)
    out = np.full(v.shape, CLEAR)
    h, w = v.shape
    green, eye, chair, dark = (palette.PEOPLE_AT[k] for k in ('mekon', 'gold', 'robot', 'suit'))
    top = np.where(v.any(axis=1))[0][0]
    for y in range(h):
        xs = np.where(v[y])[0]
        if not len(xs):
            continue
        row = y - top
        for x in range(xs[0], xs[-1] + 1):
            if row < 23:
                light = np.hypot((y - top - 5) * 1.0, (x - xs[0] - (xs[-1] - xs[0]) * 0.68) * 0.8)
                n5 = 4 if light < 3 else 3 if light < 7 else 2 if light < 12 else 1
                if not v[y, x] and row > 8:
                    n5 = 0
                out[y, x] = green + n5
                if 10 <= row <= 14 and v[y, x] and any(a <= x - xs[0] - (0 if row < 12 else -1) <= b for a, b in ((2, 9), (11, 18))):
                    out[y, x] = eye + 3
            else:
                out[y, x] = chair + (3 if v[y, x] and (y == 0 or not v[y - 1, x]) else 2 if v[y, x] else 0)
    full = out != CLEAR
    around = np.zeros(v.shape, bool)
    for d in NEXT:
        around |= shift(full.astype(int), *d).astype(bool)
    out[around & ~full] = palette.OUTLINE
    return out


def people():
    out = {}
    for n, at in DAN.items():
        out[n] = person(n, 'dan', at)
    for n, at in TREEN.items():
        out[n] = person(n, 'treen', at)
    for n in HITS:
        out[n] = hit(n)
    for n in ROBOTS:
        out[n] = robot(n)
    for n in MEKON:
        out[n] = mekon(n)
    for n, m in MIRROR.items():
        out[n] = out[m][:, ::-1]
        assert (pixels(n) == pixels(m)[:, ::-1]).all(), 'picture %02x is not the mirror of %02x' % (n, m)
    return out


if __name__ == '__main__':
    for n, a in people().items():
        save('people/p%02x' % n, a, palette.people())
