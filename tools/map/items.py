#!/usr/bin/env python3
"""Writes tools/map/map.json: every item of the original file, with its place and its format."""
import json
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dis  # noqa: E402
import shapes  # noqa: E402
from orig import GAME, MEM, ROOT, START, TAPE  # noqa: E402

items = []


def raw(name, kind, offset, length, **more):
    items.append(dict({'id': name, 'kind': kind, 'pieces': [{'file': 1, 'offset': offset, 'length': length}]}, **more))


def put(name, kind, first, last, **more):
    """An item from address `first` to before `last`."""
    raw(name, kind, GAME[0] + first - GAME[2], last - first, address='0x%04X' % first, **more)


TABLES = [  # name, first, last, what
    ('state/dan', 0xC061, 0xC08B, 'Dan, as he is and as he was: 21 bytes each'),
    ('state/others', 0xC08B, 0xC0DF, 'the Treen and the second one, the same'),
    ('state/left', 0xC0DF, 0xC133, 'those of the room before'),
    ('tables/jails', 0xC133, 0xC147, 'for each sector: way, room, line, column'),
    ('tables/states_dan', 0xC147, 0xC161, 'the routine of each state of Dan'),
    ('tables/bends', 0xC161, 0xC16D, 'looks of a crouch: Dan, a Treen to the left, to the right'),
    ('state/seed', 0xC16D, 0xC16F, 'the random number'),
    ('tables/hits_treen', 0xC16F, 0xC183, 'looks of a hit Treen, left and right'),
    ('tables/states_treen', 0xC183, 0xC1AB, 'the routine of each state of a Treen'),
    ('tables/turned', 0xC1AB, 0xC1BB, 'the pictures to mirror when Dan turns'),
    ('tables/hits_dan', 0xC1BB, 0xC1CF, 'looks of Dan when he is hit, standing and in a crouch'),
    ('tables/walks', 0xC1CF, 0xC1E7, 'the steps of a walk: Dan, a Treen to the right, to the left'),
    ('tables/looks_dan', 0xC1E7, 0xC1F8, 'the looks of Dan by their use'),
    ('tables/looks_treen', 0xC1F8, 0xC209, 'the looks of a Treen by their use'),
    ('tables/flash', 0xC209, 0xC213, 'looks that colour their cells: green, white'),
    ('tables/no_fire', 0xC213, 0xC226, 'looks that cannot fire'),
    ('tables/gun_heights', 0xC226, 0xC251, 'pairs of look and lines from the feet to the gun'),
    ('tables/state_flags', 0xC251, 0xC265, 'for each state, what it does not allow'),
    ('gfx/mines', 0xC265, 0xC285, 'four mines of 8 x 8'),
    ('tables/mine_pictures', 0xC285, 0xC28D, 'which one for each way'),
    ('tables/mine_moves', 0xC28D, 0xC29D, 'line and column for each of eight ways'),
    ('panel/ship', 0xC29D, 0xC2AF, 'columns, rows, tiles of the font'),
    ('panel/gauge', 0xC2AF, 0xC2BA, 'the same'),
    ('tables/face_states', 0xC2BA, 0xC2C4, 'the routine of each state of the talker'),
    ('panel/face', 0xC2C4, 0xC2D2, 'columns, rows, tiles of the font'),
    ('panel/planet', 0xC2D2, 0xC2E0, 'the same'),
    ('panel/mouths', 0xC2E0, 0xC2E7, 'two mouths'),
    ('panel/top', 0xC2E7, 0xC2ED, 'the top of the window, in every room'),
    ('tables/barred', 0xC2ED, 0xC2F2, 'the rooms that the parts of the key open'),
    ('tables/placed', 0xC2F2, 0xC301, 'where the parts glow: kind, place'),
    ('tables/ladders', 0xC301, 0xC33D, 'for each sector, six pairs of address and value: the look of the lifts'),
    ('tables/sectors', 0xC33D, 0xC3B8, 'for each sector: a count, then its rooms'),
    ('state/popups', 0xC3B8, 0xC3C8, 'the two messages on the screen'),
]
CODE_ROOM = [(0x9596, 0x9858), (0xCECC, 0xCF00)]


def main():
    raw('tape/header_loader', 'header', 0, 21)
    raw('tape/loader', 'basic', 21, 195)
    raw('tape/header_screen', 'header', 216, 21)
    raw('tape/block_screen', 'frame', 237, 3)
    raw('loading/screen', 'screen', 240, 6912, address='0x4000')
    raw('tape/end_screen', 'frame', 7152, 1)
    raw('tape/header_game', 'header', 7153, 21)
    raw('tape/block_game', 'frame', 7174, 3)
    put('code/turned_bytes', 'free', 0x6400, 0x6600, note='the start writes 256 turned bytes here; the first shots go here too')
    for n, (at, size) in enumerate(shapes.OBJECTS):
        put('objects/o%02x' % n, 'object', at - 2, at + size)
    put('objects/end', 'free', shapes.OBJECTS_END, shapes.OBJECTS_END + 1)
    for n, (at, size) in enumerate(shapes.ROOMS):
        put('rooms/r%02x' % n, 'room', at - 2, at + size)
    put('code/gap', 'free', shapes.ROOMS_END, START)
    code, _, _ = dis.trace([START] + dis.ENTRIES)
    known = sorted([(START, 0xC05D)] + [(0xCA77, 0xCBF2), (0xCBF6, 0xCC05), (0xCE55, 0xCECC)])
    for first, last in known:
        put('code/c%04x' % first, 'code', first, last)
    put('code/pad', 'free', 0xC05D, 0xC061)
    for name, first, last, what in TABLES:
        put(name, 'table', first, last, note=what)
    at = 0xC3C8
    for n in range(0x24):
        w, h = MEM[at], MEM[at + 1]
        put('messages/m%02x' % n, 'message', at, at + 2 + w * h, columns=w, rows=h)
        at += 2 + w * h
    for name, first, last, what in [
            ('tables/corners', at, 0xC80D, 'four corners for a message'),
            ('state/queue', 0xC80D, 0xC815, 'the messages to come'),
            ('tables/tips', 0xC815, 0xC81D, 'the message of each tip'),
            ('tables/robot_walks', 0xC81D, 0xC82D, 'right, left'),
            ('tables/robot_hops', 0xC82D, 0xC83D, 'lines of each pass of a hop, and 0x80'),
            ('tables/mekon_floats', 0xC83D, 0xC845, 'his looks'),
            ('sounds/take', 0xC845, 0xC84A, 'five numbers of a sound'), ('sounds/shot', 0xC84A, 0xC84F, 'the same'),
            ('sounds/ouch', 0xC84F, 0xC854, 'the same'), ('sounds/crush', 0xC854, 0xC859, 'the same'),
            ('sounds/break', 0xC859, 0xC85E, 'the same'), ('sounds/treen', 0xC85E, 0xC863, 'the same'),
            ('texts/pages', 0xC863, 0xCA77, 'texts of the pages and the best scores'),
            ('state/blast', 0xCBF2, 0xCBF6, 'the explosion'),
            ('tables/bright_stars', 0xCC05, 0xCC1A, 'ten stars on the screen'),
            ('panel/asteroid', 0xCC1A, 0xCC20, 'columns, rows, tiles of the font'),
            ('tables/sine', 0xCC20, 0xCD20, '256 numbers of a sine'),
            ('texts/story', 0xCD20, 0xCE55, 'the text that goes by on the front page')]:
        put(name, 'table', first, last, note=what)
    put('code/gap2', 'free', 0xCECC, 0xCF00)
    put('people/sizes', 'table', 0xCF00, 0xD000, note='for each picture: offset, columns, lines')
    put('people/notes', 'free', 0xD000, 0xD100, note='64 numbers that no code uses')
    seen, end = {}, 0xD100
    for n in range(64):
        w, h, _, at = shapes.frame(n)
        if w and h and at not in seen:
            seen[at] = n
            put('people/p%02x' % n, 'picture', at, at + w * h, width_bytes=w, height=h)
    for at in sorted(seen):
        if at > end:
            put('people/gap%04x' % end, 'free', end, at)
        w, h, _, _ = shapes.frame(seen[at])
        end = max(end, at + w * h)
    put('people/gap%04x' % end, 'free', end, 0xE500)
    put('tiles/a', 'tiles', 0xE500, 0xED00, count=256)
    put('tiles/a_colours', 'table', 0xED00, 0xEE00, note='a colour for each tile')
    put('tiles/b', 'tiles', 0xEE00, 0xF600, count=256)
    put('tiles/b_colours', 'table', 0xF600, 0xF700, note='the same')
    put('tiles/font', 'tiles', 0xF700, 0xFF00, count=256)
    put('tiles/font_colours', 'table', 0xFF00, 0x10000, note='the same')
    raw('tape/end_game', 'frame', len(TAPE) - 1, 1)
    items.sort(key=lambda i: i['pieces'][0]['offset'])
    with open(os.path.join(ROOT, 'tools', 'map', 'map.json'), 'w') as f:
        f.write('[\n' + ',\n'.join(json.dumps(i) for i in items) + '\n]\n')


if __name__ == '__main__':
    main()
