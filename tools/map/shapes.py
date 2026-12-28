#!/usr/bin/env python3
"""Decoders for the original's rooms, tiles and sprites.

build(room) gives a Room: tiles (the 0x5F00 map), flags (the 0x5C00 map) and the
list of what the room has that can be shot, switched or taken. frame(n) gives a sprite.
"""
from orig import MEM

TILES_A, COLOUR_A = 0xE500, 0xED00
TILES_B, COLOUR_B = 0xEE00, 0xF600
FONT, COLOUR_FONT = 0xF700, 0xFF00
SPRITES, SPRITE_DATA = 0xCF00, 0xD100
SOLID, SET_B, FRONT = 0x40, 0x10, 0x80


def word(a):
    return MEM[a] | MEM[a + 1] << 8


def table(at, count):
    """The addresses and lengths of `count` records that follow one another."""
    out = []
    for _ in range(count):
        n = word(at)
        out.append((at + 2, n))
        at += 2 + n
    return out, at


OBJECTS, OBJECTS_END = table(0x6600, 256)
ROOMS, ROOMS_END = table(OBJECTS_END + 1, 256)


class Room:
    def __init__(self, number, broken=False):
        self.number = number
        self.tiles, self.flags = bytearray(768), bytearray(768)
        self.things = []
        self.used = set()
        self.cell_object = [-1] * 768
        self.broken = broken
        self.add(number)
        self.object(0, 0, 0)            # the frame

    def add(self, number, depth=0):
        at, n = ROOMS[number]
        for p in range(at, at + n, 3):
            kind, low, high = MEM[p:p + 3]
            if kind == 0xFF:
                self.add(low, depth + 1)
                continue
            if 0xC8 <= kind < 0xD6 and not kind & 1:
                self.things.append((kind, low | (high & 3) << 8))
                if self.broken:         # as it is after a shot
                    kind, high = kind | 1, high & 0x7F
            self.object(kind, low | (high & 3) << 8, (high & 0x40) >> 2 | (high & 0x80) >> 1)

    def object(self, kind, at, flag):
        self.used.add((kind, flag))
        p, n = OBJECTS[kind]
        end = p + n
        while p < end and at < 640:
            t = MEM[p]
            p += 1
            if t:
                self.tiles[at] = t
                self.flags[at] = self.flags[at] & 0xCF | flag
                self.cell_object[at] = kind
                at += 1
            else:
                at += MEM[p] or 256
                p += 1


def tile(t, flag):
    base, colour = (TILES_B, COLOUR_B) if flag & SET_B else (TILES_A, COLOUR_A)
    return MEM[base + 8 * t:base + 8 * t + 8], MEM[colour + t]


def frame(n):
    """(width in bytes, height, bytes) of a sprite."""
    e, d, w, h = MEM[SPRITES + 4 * n:SPRITES + 4 * n + 4]
    at = SPRITE_DATA + (e | d << 8)
    return w, h, MEM[at:at + w * h], at
