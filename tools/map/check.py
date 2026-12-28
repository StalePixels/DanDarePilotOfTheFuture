#!/usr/bin/env python3
"""Decodes every item of map.json, and lists the bytes of the file that are in none.

It stops when an item is outside the file or over another one, when a room names an object that is
not there, or when a table has a room or a picture that is not there. The pictures go to build/map/.
"""
import json
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import shapes  # noqa: E402
from orig import GAME, MEM, OUT, TAPE, colour, png, screen_rows  # noqa: E402

FAULTS = []


def need(ok, text):
    if not ok:
        FAULTS.append(text)


def bitmap(data, width, height):
    return [[(255, 255, 255) if data[y * width + x // 8] >> (7 - x % 8) & 1 else (0, 0, 0) for x in range(width * 8)]
            for y in range(height)]


def check(item):
    piece = item['pieces'][0]
    at, n, kind, name = piece['offset'], piece['length'], item['kind'], item['id']
    data = TAPE[at:at + n]
    address = int(item['address'], 16) if 'address' in item else None
    if address is not None and address != 0x4000:
        need(at - GAME[0] == address - GAME[2], name + ': the offset and the address do not agree')
        need(bytes(MEM[address:address + n]) == data, name + ': the memory has other bytes')
    path = os.path.join(OUT, name + '.png')
    if kind == 'header':
        x = 0
        for b in data[2:]:
            x ^= b
        need(data[:2] == b'\x13\0' and not x, name + ': not a tape header')
    elif kind == 'screen':
        png(path, screen_rows(data))
    elif kind == 'object':
        need(n == 2 + data[0] + 256 * data[1], name + ': the length is wrong')
        p, end = 2, n
        while p < end:
            p += 1 if data[p] else 2
        need(p == end, name + ': does not end where the next one starts')
    elif kind == 'room':
        number = int(name[-2:], 16)
        need((n - 2) % 3 == 0, name + ': not a row of three bytes')
        for p in range(2, n, 3):
            if data[p] == 0xFF:
                if not shapes.ROOMS[data[p + 1]][1]:
                    print('note: %s takes in room %02x, which is empty' % (name, data[p + 1]))
            else:
                if not shapes.OBJECTS[data[p]][1]:
                    print('note: %s names object %02x, which is empty: it draws nothing' % (name, data[p]))
        if n > 2:
            r = shapes.Room(number)
            rows = []
            for y in range(160):
                row = []
                for x in range(32):
                    c = (y >> 3) * 32 + x
                    glyph, a = shapes.tile(r.tiles[c], r.flags[c])
                    row += [colour(a, glyph[y & 7] >> (7 - b) & 1) for b in range(8)]
                rows.append(row)
            png(path, rows)
    elif kind == 'message':
        need(n == 2 + item['columns'] * item['rows'], name + ': the length is wrong')
    elif kind == 'picture':
        png(path, bitmap(data, item['width_bytes'], item['height']))
    elif kind == 'tiles':
        png(path, bitmap(bytes(data[(y >> 3 << 5 | x) * 8 + (y & 7)] for y in range(64) for x in range(32)), 32, 64))


def tables():
    at = 0xC33D
    seen = {}
    for sector in range(5):
        for n in range(MEM[at]):
            room = MEM[at + 1 + n]
            need(room not in seen, 'room %02x is in two sectors' % room)
            seen[room] = sector
        at += 1 + MEM[at]
    need(at == 0xC3B8, 'the sectors do not end where the next table starts')
    for n in range(5):
        need(shapes.ROOMS[MEM[0xC134 + 4 * n]][1], 'a jail is in no room')
        need(MEM[0xC2ED + n] in seen, 'a barred room is in no sector')


def main():
    with open(os.path.join(HERE, 'map.json')) as f:
        items = json.load(f)
    used = bytearray(len(TAPE))
    for item in items:
        for p in item['pieces']:
            need(p['offset'] >= 0 and p['offset'] + p['length'] <= len(TAPE), item['id'] + ' is outside the file')
            for n in range(p['offset'], p['offset'] + p['length']):
                if used[n]:
                    FAULTS.append('%s is over another item at %d' % (item['id'], n))
                    break
                used[n] = 1
        check(item)
    tables()
    n = 0
    while n < len(TAPE):
        if not used[n]:
            e = n
            while e < len(TAPE) and not used[e]:
                e += 1
            print('in no item: %d to %d (0x%04X)' % (n, e - 1, n - GAME[0] + GAME[2]))
            n = e
        n += 1
    for f in FAULTS:
        print(f)
    print('%d items, %d faults' % (len(items), len(FAULTS)))
    return bool(FAULTS)


if __name__ == '__main__':
    sys.exit(main())
