#!/usr/bin/env python3
"""Writes gfx/pictures.json: where the original's pictures are, and the RAM for them."""
import json
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, 'map'), os.path.join(HERE, 'art')]
import people  # noqa: E402
import shapes  # noqa: E402
from orig import GAME, ROOT  # noqa: E402

TILE_SETS = (('a', shapes.TILES_A), ('b', shapes.TILES_B), ('f', shapes.FONT))


def main():
    pictures = [{'id': 'tiles/%s%d' % (name, half), 'region': 'game', 'address': '0x%04X' % (at + 1024 * half), 'kind': 'font',
                 'width_bytes': 1, 'height': 8, 'count': 128, 'sets': ['tiles']}
                for name, at in TILE_SETS for half in (0, 1)]
    for n in sorted(list(people.DAN) + list(people.TREEN) + list(people.HITS) + list(people.ROBOTS) + list(people.MEKON)
                    + list(people.MIRROR)):
        w, h, _, at = shapes.frame(n)
        pictures.append({'id': 'people/p%02x' % n, 'region': 'game', 'address': '0x%04X' % at, 'kind': 'bitmap',
                         'width_bytes': w, 'height': h, 'sets': ['people']})
    table = {
        'regions': [{'name': 'game', 'page': 48, 'first': '0x%04X' % GAME[2],
                     'pieces': [{'file': 1, 'offset': GAME[0], 'length': GAME[1]}]}],
        'groups': [{'name': 'tiles', 'region': 'game', 'page': 54, 'pages': 6, 'pictures': ['tiles']},
                   {'name': 'people', 'region': 'game', 'page': 60, 'pages': 6, 'pictures': ['people']}],
        'sets': [{'name': 'tiles', 'first': 0, 'count': 256}, {'name': 'people', 'first': 0, 'count': 256}],
        'pictures': pictures,
        'data': [{'id': 'rooms', 'region': 'game', 'address': '0x6600', 'length': 0x9596 - 0x6600},
                 {'id': 'facts', 'region': 'game', 'address': '0xC133', 'length': 0x730},
                 {'id': 'looks', 'region': 'game', 'address': '0xCF00', 'length': 256},
                 {'id': 'texts', 'region': 'game', 'address': '0xC863', 'length': 0xCA77 - 0xC863},
                 {'id': 'story', 'region': 'game', 'address': '0xCD20', 'length': 0xCE55 - 0xCD20},
                 {'id': 'font', 'region': 'game', 'address': '0xF700', 'length': 0x900}],
    }
    with open(os.path.join(ROOT, 'gfx', 'pictures.json'), 'w') as f:
        json.dump(table, f, indent=1)
        f.write('\n')


if __name__ == '__main__':
    main()
