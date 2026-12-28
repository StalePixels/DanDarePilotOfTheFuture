#!/usr/bin/env python3
"""Paints the tiles of the rooms: art/tiles/*.png.

The original draws light with dots. This program looks at each tile in the rooms that use it,
reads the dots as a shade, and gives the shade a colour of the material that the tile's own two
colours stand for. Edges to the light become lighter and the others darker. A tile gets what most of
its places give it. Nothing in here has a shape of the original.
"""
import os
import sys
from collections import Counter
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'map'))
import palette  # noqa: E402
import shapes  # noqa: E402
from orig import MEM, ROOT  # noqa: E402

MATERIAL = {1: 'wall', 2: 'enamel', 3: 'rose', 4: 'green', 5: 'steel', 6: 'brass', 7: 'silver'}


def bits(rows):
    return np.unpackbits(np.frombuffer(bytes(rows), np.uint8).reshape(8, 1), axis=1)


def shift(a, dy, dx, fill=0):
    """a moved so that out[y, x] is a[y + dy, x + dx]."""
    h, w = a.shape
    out = np.full_like(a, fill)
    out[max(0, -dy):min(h, h - dy), max(0, -dx):min(w, w - dx)] = \
        a[max(0, dy):min(h, h + dy), max(0, dx):min(w, w + dx)]
    return out


NEXT = ((-1, 0), (1, 0), (0, -1), (0, 1))
NEAR = [(y, x) for y in range(-2, 3) for x in range(-2, 3) if (y, x) != (0, 0) and abs(y) + abs(x) < 4]


def shades(v, pair, dotted=True):
    """0 to 1 for each pixel: the dots of the original as a shade. And where there are dots."""
    alone = np.ones(v.shape, bool)
    for d in NEXT:
        alone &= (shift(v, *d, fill=9) != v)
    count = sum(shift(alone.astype(int), *d) for d in NEAR)
    dots = alone & (count >= 2)
    area = dots.copy()
    for d in NEXT:
        area |= shift(dots.astype(int), *d).astype(bool)
    # Lines of one pixel, one after the other, are a shade too.
    for d in ((0, 1), (1, 0)):
        def at(n):
            return shift(v, d[0] * n, d[1] * n, 9)
        run = (at(1) != v) & (at(-1) != v) & (at(1) < 2) & (at(-1) < 2) & (at(2) == v) & (at(-2) == v)
        for n in (-1, 0, 1):
            area |= shift(run.astype(int), d[0] * n, d[1] * n).astype(bool)
    if not dotted:
        area[:] = False
    total, weight = np.zeros(v.shape), np.zeros(v.shape)
    for y in range(-1, 3):
        for x in range(-1, 3):
            same = shift(pair, y, x, -1) == pair
            total += same * shift(v, y, x)
            weight += same
    return np.where(area, np.round(total / weight * 4) / 4, v.astype(float)), area


def colour(ink, paper, bright, shade, lift, brass):
    """The index of a shade of 0 to 1 in the material of a pair of colours."""
    if brass and paper == 0 and ink in (4, 6, 7):
        if shade == 0:
            return palette.BLACK
        first, last = {4: (0, 3), 6: (2, 5), 7: (4, 6)}[ink]
        return palette.FRONT['brass'] + max(1, min(7, round(first + shade * (last - first)) + lift))
    if ink == 0:
        ink, shade = paper, 1 - shade
    elif paper:
        ink, shade = (ink, 1) if shade >= 0.5 else (paper, 1)
    if ink == 0:
        return palette.BLACK
    name = MATERIAL[ink]
    top = 6 if bright else 5 if ink == 4 else 4
    if name == 'wall':
        if shade == 0:
            return 0
        n = round(shade * (6 if bright else 4)) + lift
        return palette.WALL_AT + max(0, min(7, n))
    if name in ('steel', 'silver'):
        top -= 1 if bright else 0
    n = round(shade * top)
    if shade == 0:
        return palette.BLACK
    return palette.FRONT[name] + max(1, min(7, n + lift))


def paint(cells, wide, high, brass=(), dotted=True, special=None):
    """cells: for each cell (glyph, colours, front). brass: cells of a brass pipe. Gives an array of indexes."""
    v = np.zeros((high * 8, wide * 8), int)
    pair = np.zeros_like(v)
    low = np.zeros(v.shape, bool)
    for n, (glyph, attr, front) in enumerate(cells):
        y, x = n // wide * 8, n % wide * 8
        v[y:y + 8, x:x + 8] = bits(glyph)
        pair[y:y + 8, x:x + 8] = attr & 0x7F
        low[y:y + 8, x:x + 8] = not front
    shade, dots = shades(v, pair, dotted)
    out = np.zeros_like(v)
    # Light comes from above and the left.
    solid = shade > 0.6
    inv = (pair & 7) == 0
    lit = np.where(inv, ~solid, solid)
    over, under = shift(lit.astype(int), -1, 0, 1), shift(lit.astype(int), 1, 0, 1)
    left, right = shift(lit.astype(int), 0, -1, 1), shift(lit.astype(int), 0, 1, 1)
    lift = np.where(dots, 0, ((over == 0) | (left == 0)).astype(int) - ((under == 0) | (right == 0)).astype(int))
    # Black that goes on to an empty place is empty too.
    dark = (shade == 0) & (pair >> 3 & 7 == 0) & ((pair & 7) != 0)
    dark |= (shade == 1) & inv & False
    empty = low & (pair >> 3 & 7 == 0)
    # But not through a line of one pixel, such as the joints of a wall.
    room = dark | empty
    block = room & shift(room.astype(int), 0, 1).astype(bool) & shift(room.astype(int), 1, 0).astype(bool) & shift(room.astype(int), 1, 1).astype(bool)
    dark &= block | shift(block.astype(int), 0, -1).astype(bool) | shift(block.astype(int), -1, 0).astype(bool) | shift(block.astype(int), -1, -1).astype(bool)
    while True:
        more = empty.copy()
        for d in NEXT:
            more |= shift(empty.astype(int), *d).astype(bool)
        more &= dark | empty
        if (more == empty).all():
            break
        empty = more
    for y in range(v.shape[0]):
        for x in range(v.shape[1]):
            p = pair[y, x]
            if empty[y, x]:
                continue
            if special:
                got = special(p & 7, p >> 3 & 7, p >> 6, shade[y, x], lift[y, x])
                if got is not None:
                    out[y, x] = got
                    continue
            out[y, x] = colour(p & 7, p >> 3 & 7, p >> 6, shade[y, x], lift[y, x], (y >> 3) * wide + (x >> 3) in brass)
    return out


def room_cells(r, rows=20):
    return [shapes.tile(r.tiles[n], r.flags[n]) + (r.tiles[n] >= 8,) for n in range(32 * rows)]


def pipes(r):
    """The cells of the big pipes. The original has green, yellow and white side by side for one."""
    inks = {}
    for n in range(640):
        g, a = shapes.tile(r.tiles[n], r.flags[n])
        inks.setdefault(r.cell_object[n], []).append((n, a & 7))
    out = set()
    for cells in inks.values():
        have = Counter(i for _, i in cells)
        if min(have[4], have[6], have[7]) and have[6] * 5 > len(cells) and not have[2]:
            out.update(n for n, _ in cells)
    return out


def one_room(n):
    """[(set, tile, pixels)] of a room, whole and with its guns broken."""
    out = []
    for broken in (False, True):
        r = shapes.Room(n, broken)
        if broken and not r.things:
            continue
        got = paint(room_cells(r), 32, 20, pipes(r))
        for c in range(640):
            y, x = c // 32 * 8, c % 32 * 8
            out.append((r.flags[c] >> 4 & 1, r.tiles[c], got[y:y + 8, x:x + 8].tobytes()))
    return out


def tiles():
    """{(set, tile): 8x8 array} from all rooms."""
    votes = {}
    with ProcessPoolExecutor(max(1, (os.cpu_count() or 2) // 2)) as pool:
        for room in pool.map(one_room, [n for n in range(256) if shapes.ROOMS[n][1]]):
            for s, t, pixels in room:
                votes.setdefault((s, t), Counter())[pixels] += 1
    out = {}
    for s in (0, 1):
        for t in range(256):
            if (s, t) in votes:
                out[s, t] = vote(votes[s, t])
            else:
                g, a = shapes.tile(t, s << 4)
                out[s, t] = paint([(g, a, True)], 1, 1)
    return out


def vote(counter):
    """The most common index of each pixel."""
    all_of = np.stack([np.frombuffer(k, int).reshape(8, 8) for k in counter])
    weight = np.array(list(counter.values()))
    out = np.zeros((8, 8), int)
    for y in range(8):
        for x in range(8):
            c = Counter()
            for v, w in zip(all_of[:, y, x], weight):
                c[int(v)] += int(w)
            out[y, x] = c.most_common(1)[0][0]
    return out


def save(name, array, colours):
    im = Image.fromarray(array.astype(np.uint8), 'P')
    im.putpalette([v for c in colours for v in palette.full(c)])
    path = os.path.join(ROOT, 'art', name + '.png')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path)


# --- the pictures in the original's font -------------------------------------

def of(ramp, first, last, shade, lift):
    if shade == 0 and first == 0:
        return palette.BLACK
    return palette.FRONT[ramp] + max(1, min(7, round(first + shade * (last - first)) + lift))


def talker(ink, paper, bright, shade, lift):
    """The Mekon: his skin is one green, whatever the colours of a cell are."""
    if ink == 1 or (paper == 1 and shade < 0.5):
        return of('deck', 2, 4, 1 if ink == 1 else 0.5, 0)
    first, last = {4: (0, 5) if bright else (0, 4), 5: (0, 6), 7: (2, 7)}.get(ink, (0, 5))
    return of('green', first, last, shade, lift)


def planet(ink, paper, bright, shade, lift):
    if ink in (4, 5):
        return of('deck', 0, {4: 3, 5: 5}[ink] + bright, shade, lift)
    return None


# address, dotted, colours
PICTURES = [(0xC29D, False, None), (0xC2AF, False, None), (0xC2C4, True, talker), (0xC2D2, True, planet)]


def font():
    """The font's tiles that the original prints with their own colours."""
    def glyph(t):
        return MEM[shapes.FONT + 8 * t:shapes.FONT + 8 * t + 8], MEM[shapes.COLOUR_FONT + t], True
    out = [paint([glyph(t)], 1, 1, dotted=False) for t in range(256)]
    for at, dotted, special in PICTURES:
        w, h = MEM[at], MEM[at + 1]
        cells = MEM[at + 2:at + 2 + w * h]
        got = paint([glyph(t) for t in cells], w, h, dotted=dotted, special=special)
        got[got >= 128] = palette.BLACK
        for n, t in enumerate(cells):
            y, x = n // w * 8, n % w * 8
            out[t] = got[y:y + 8, x:x + 8]
    for t in range(256):
        out[t] = np.where(out[t] == 0, palette.BLACK, out[t])
    return out


if __name__ == '__main__':
    got = tiles()
    everything = {'a': [got[0, t] for t in range(256)], 'b': [got[1, t] for t in range(256)], 'f': font()}
    for name, images in everything.items():
        for half in (0, 1):
            save('tiles/%s%d' % (name, half), np.concatenate(images[half * 128:half * 128 + 128]), palette.tiles())
