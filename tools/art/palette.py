"""The colours, as red, green and blue from 0 to 7.

Layer 2, set `tiles`:
    0          nothing: what is behind shows, and so do people
    1 to 127   things in front of people. The program gives them the priority bit
    128 to 191 the wall and the sky, behind people
Sprites, set `people`. Index 227 is transparent everywhere.
"""


def full(c):
    """A colour as the PNG has it."""
    return tuple(round(v * 255 / 7) for v in c)


# A material is a row of 8 shades, from dark to light.
STEEL = [(0, 0, 0), (0, 1, 1), (0, 2, 2), (1, 3, 3), (2, 4, 4), (3, 5, 5), (5, 6, 6), (7, 7, 7)]
SILVER = [(0, 0, 0), (1, 1, 1), (2, 2, 2), (3, 3, 4), (4, 4, 5), (5, 5, 6), (6, 6, 7), (7, 7, 7)]
ENAMEL = [(0, 0, 0), (1, 0, 0), (2, 0, 0), (4, 0, 0), (5, 1, 0), (6, 1, 1), (7, 3, 2), (7, 5, 4)]
ROSE = [(1, 0, 0), (2, 0, 0), (4, 0, 1), (5, 1, 1), (6, 2, 2), (7, 3, 3), (7, 5, 5), (7, 7, 7)]
BRASS = [(0, 0, 0), (2, 1, 0), (3, 1, 0), (4, 2, 0), (5, 3, 0), (6, 5, 1), (7, 6, 3), (7, 7, 6)]
GREEN = [(0, 0, 0), (0, 1, 0), (0, 2, 1), (0, 3, 1), (1, 4, 1), (2, 5, 2), (4, 7, 3), (6, 7, 5)]
DECK = [(0, 0, 0), (0, 0, 1), (1, 1, 2), (1, 2, 3), (2, 3, 4), (3, 4, 5), (4, 5, 6), (6, 7, 7)]
FRONT = {'steel': 8, 'silver': 16, 'enamel': 24, 'rose': 32, 'brass': 40, 'green': 48, 'deck': 56}
RAMPS = {'steel': STEEL, 'silver': SILVER, 'enamel': ENAMEL, 'rose': ROSE, 'brass': BRASS, 'green': GREEN, 'deck': DECK}
BLACK = 1               # black in front

# Behind people
WALL = [(0, 0, 0), (0, 0, 1), (0, 0, 2), (0, 1, 2), (0, 1, 3), (1, 1, 3), (1, 2, 4), (1, 2, 5)]
WALL_AT = 128
SKY = [(0, 0, 0), (0, 0, 1), (0, 0, 2), (0, 1, 2), (0, 1, 3), (1, 2, 3), (1, 2, 4), (2, 3, 4)]
SKY_AT = 136


def tiles():
    p = [(0, 0, 0)] * 256
    for name, at in FRONT.items():
        p[at:at + 8] = RAMPS[name]
    p[WALL_AT:WALL_AT + 8] = WALL
    p[SKY_AT:SKY_AT + 8] = SKY
    p[227] = (7, 0, 7)
    return p


# --- people ------------------------------------------------------------------

OUTLINE = 1
PEOPLE = {
    'uniform': [(1, 1, 0), (1, 2, 0), (2, 4, 1), (4, 5, 2), (6, 7, 4)],
    'skin': [(3, 1, 0), (5, 2, 1), (6, 4, 2), (7, 5, 4), (7, 7, 6)],
    'hair': [(1, 0, 0), (2, 1, 0), (3, 1, 0), (5, 2, 0), (6, 4, 1)],
    'leather': [(1, 0, 0), (2, 1, 0), (3, 2, 1), (4, 3, 1), (6, 5, 3)],
    'gun': [(1, 1, 1), (2, 2, 3), (4, 4, 5), (6, 6, 7), (7, 7, 7)],
    'gold': [(3, 1, 0), (5, 3, 0), (7, 5, 0), (7, 7, 2), (7, 7, 6)],
    'treen': [(0, 1, 0), (0, 3, 0), (1, 5, 1), (3, 7, 2), (6, 7, 5)],
    'suit': [(2, 0, 0), (4, 1, 0), (6, 2, 0), (7, 4, 1), (7, 6, 4)],
    'flash': [(4, 1, 0), (6, 2, 0), (7, 5, 0), (7, 7, 2), (7, 7, 7)],
    'mekon': [(0, 2, 0), (1, 3, 0), (2, 5, 1), (4, 6, 2), (6, 7, 4)],
    'robot': [(1, 1, 2), (2, 2, 4), (3, 4, 5), (5, 6, 7), (7, 7, 7)],
    'beam': [(0, 3, 5), (0, 6, 7), (5, 7, 7), (7, 7, 7), (7, 7, 7)],
    'mine': [(4, 0, 0), (7, 1, 0), (7, 4, 0), (7, 7, 2), (7, 7, 7)],
}
PEOPLE_AT = {name: 8 + 8 * n for n, name in enumerate(PEOPLE)}


def people():
    p = [(0, 0, 0)] * 256
    p[OUTLINE] = (0, 0, 0)
    for name, at in PEOPLE_AT.items():
        p[at:at + 5] = PEOPLE[name]
    p[227] = (7, 0, 7)
    return p
