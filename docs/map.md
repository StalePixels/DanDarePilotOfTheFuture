# The original

`DANDARE1.TAP`, 47114 bytes, CRC32 0x7E854DA5. A 48K game. All numbers in here are facts about it. `tools/map/map.json` has every item with its place, `tools/map/check.py` decodes them all, and `tools/map/shapes.py` has the decoders.

## The file and the memory

| Block | Place in the file | In memory |
|---|---|---|
| a loader in BASIC | `24:191` | |
| the loading screen | `240:6912` | 0x4000 |
| the game | `7177:39936` | 0x6400 to 0xFFFF, plain |

An offset in the file is 7177 + (address - 0x6400). The loader starts the game at 0x9858. Nothing is packed or moved. The start writes over 0x6400 to 0x64FF, and clears 0x5C00 to 0x63FF for its variables. An interrupt of mode 2 goes to 0xB62B, 50 times a second.

| Address | What |
|---|---|
| 0x6600 | 256 objects |
| 0x7DC9 | 256 rooms |
| 0x9858 | code |
| 0xC061 | state, tables, messages, sounds |
| 0xC863 | texts of the pages, best scores |
| 0xCA77 | the end of the asteroid, its sine, the story |
| 0xCE55 | the story's scroll |
| 0xCF00 | sizes of the people |
| 0xD100 | the people |
| 0xE500, 0xED00 | tile set A, its colours |
| 0xEE00, 0xF600 | tile set B, its colours |
| 0xF700, 0xFF00 | the font and more tiles, their colours |

## Time

A pass of the main loop at 0x9CE4 has three HALTs, so it is three frames: 16.7 passes a second. All rates below are for a pass unless they say otherwise. A sound of the speaker stops the game while it plays: see [Sounds](#sounds).

The order in a pass. A line is a HALT.

1. The second one moves. The end of the clock and what caught Dan are looked at. Then the next pass starts: controls, energy, shots, talker, guns, mines, the key, Dan.
2. Dan is drawn. If he leaves, the next room comes at once. Shots, energy.
3. The Treen moves. Messages, shots.

## Rooms

The map is 32 rooms wide and 8 high: room + 1 is on the right, room + 32 below. 126 rooms are there. A room has 32 columns and 20 rows of cells.

**Objects**: a length (2 bytes), then tiles. A 0 and a number n skip n cells, and 256 when n is 0. An object goes on over the end of a row.

**Rooms**: a length, then three bytes for each object: its number, and its place. The place is row * 32 + column in the low ten bits. Bit 14 takes tile set B. Bit 15 makes the object solid. The number 0xFF takes in the objects of another room, which the second byte names. Object 0, the frame, goes over every room.

**Tiles**: 8 bytes, and one colour. Tiles 0 to 7 are empty: people show in front of them. A cell with any other tile hides a person completely.

Tiles from 0xFC move: 0xFF rolls up and 0xFE down, a line each four frames. 0xFD and the cell under it are the lamps of a lift. 0xFC is a lamp that blinks.

**Sectors**: 0xC33D has five lists of rooms, for the sectors 1 to 5. A room in none keeps the sector of the one before.

**Things**: objects 0xC8 to 0xD5 with an even number are things of a kind (number - 0xC8) / 2. The odd number after each is what is left of it. A room keeps what was shot or taken until the next game.

| Kind | What | Solid |
|---|---|---|
| 0 | a gun on the floor or wall, 5 columns | yes |
| 1 | a gun under a ceiling | yes |
| 2 | a gun on the left | yes |
| 3 | a floor gun, which Dan and robots can crush | yes |
| 4 | energy | no |
| 5 | ammunition | no |
| 6 | a part of the key | no |

A shot breaks a solid thing when it hits a solid cell with the line within 16 under the thing's line and within 5 columns of it.

**The key**: five parts, in rooms 0x38, 0x53, 0x94, 0xB9 and 0xFF. Dan carries one at a time, to the first five columns of room 0x8F. Each part that he brings takes away the bars (objects 0xAA and 0xAB) of one room, in the order of 0xC2ED. After the fifth, the clock is set to 11 minutes and a door at the left of room 0x8F opens: columns 0 to 2, rows 10 to 15. Room 0x4B is the way home.

## People

A record has 21 bytes, and then the same again as it was a pass before.

| Byte | What |
|---|---|
| 0 | bits 0 to 4: the state. Bit 6: looks to the left. Bit 7: is drawn |
| 1, 2 | the lowest line, and the column |
| 3 | the look: a number in 0xCF00 |
| 4 | the row of 8 steps of the walk |
| 6 | where the hit is played |
| 8 | the step |
| 9 | counts in a jump, a fall and more |
| 10 | what he wants: 1 right, 2 left, 4 down, 8 up, 16 fire |
| 11 | counts in a crouch. A robot: how long it is stunned |
| 12 | how he leaves: 4 left, 5 right, 6 up, 7 down, 8 is gone |
| 13 | the state before a hit |
| 14 | what the state does not allow (0xC251): 1 drawing, 4 steering, 8 harm, 0x20 walking, 0x40 firing, 0x80 standing |

A step of a walk is a look, or 0x40: one column on. Eight steps are 24 pixels, and the looks have the body at other places in their three columns.

**The states**: 0 not there, 1 walks or stands, 4 jumps, 5 in a lift, 6 in a crouch, 7 falls, 8 lands, 9 is hit, 10 to 12 turns. Only Treens: 13 aims, 14 fires, 15 lowers the gun, 16 and 17 kneel, 18 fires from the knee, 19 comes after Dan in a lift.

- **Jump**: lines -4, -3, -2, -1 and then down 4 to 8 at most each pass, 9 passes. It needs two solid cells under him, or a step to the side.
- **Fall**: 5 lines more in each pass. After 13 passes Dan is hurt, but not in a lift shaft.
- **On an edge**: with fewer than 3 solid cells under him and no key, he walks on the way he looks.
- **Lift**: up or down beside its marks, 4 lines a pass, 8 passes at least. The marks are tiles 0xFF (up) and 0xFE (down) at the head. It stops at a line without bit 2 where there is a mark, 0xB0 and 0xF8 too.
- **Things**: Dan takes a thing when he lands on it from a jump or a fall, within 2 columns and 16 lines.
- **Shots**: every second pass with fire down. Ten in the air for all. A shot goes one column a frame, three a pass. It goes 6 to 21 columns, or as many as are left when Dan has less than 20.

**Treens**: sectors 1, 2 and 5 have two, sector 3 has one and a robot, sector 4 two robots. A room has a bit for its Treen. A shot clears it in three cases of four. A Treen comes in at a door: a floor of six solid cells with four free rows over it, on the left or the right. It turns to Dan when he is ten columns behind it, fires in one of 16 passes when he is within 40 lines and further than 5 columns, jumps over a low wall and turns at a high one. When it touches Dan, he loses 16 of energy in sectors 1 and 2 and goes to a cell from sector 3 on.

**Robots** hop along 0xC82D. One with look 0x32 lets a mine go. A shot stuns it for 63 passes, and then it crushes floor guns.

**The Mekon** is a picture in room 0x3F, and nothing can touch him.

**Mines**: three at a time. A gun of the room, at random, lets one go in one of four passes. 8 lines and a column a pass. Each pass in Dan takes 3 of energy.

## The numbers of a game

- **The clock** starts at 2 hours, and counts seconds of 50 interrupts. Each minute takes one of energy. At 50 minutes past and 20 minutes past, the talker comes.
- **Energy**: 0 to 103. It changes by one, twice a pass, until the change is over. At 0 Dan is caught.
- **Caught**: ten minutes go by, and Dan is in the cell of his sector (0xC133) with full energy and 32 shots at least.
- **Ammunition**: 64 at most.
- **Score**: a Treen 50, a floor gun crushed 75, a part of the key 500, and 3000 when it is in its place.
- **Random numbers**: n = 41 * n + 1 in 16 bits, from 12345, and the high byte counts. Many places take the refresh register or the frame counter instead.

## Messages

At 0xC3C8, one after the other: columns, rows, letters. A queue at 0xC80D has the numbers of up to six. Two show at once, the first at the top, the second at the bottom, left or right at random, for 50 to 65 passes. Message 3 ends with the number of the sector. Message 13 is the name of the game, in 16 x 3 tiles.

Eight tips show once in a game (0xC815).

## Sounds

`0xC02C` plays five numbers: a wait, how many tones, what each tone adds to the wait, how many bits a tone has, and eight bits. For each bit, the next bit of the row goes to the speaker, and then the wait goes by: 45 T-states and 13 for each count.

| Address | When | Length |
|---|---|---|
| 0xC845 | Dan takes energy or ammunition | 64 ms |
| 0xC84A | a shot | 7.5 ms |
| 0xC84F | Dan is hit | 79 ms |
| 0xC854 | a floor gun is crushed | 33 ms |
| 0xC859 | a thing breaks | 34 ms |
| 0xC85E | a Treen is hit | 29 ms |

There is no music.

## Before and after a game

The front page changes with the best scores each 256 frames. 1 goes to the page of the controls, fire starts. The ship flies over the asteroid, then Digby waits.

CAPS SHIFT and 3 give the game up. CAPS SHIFT and SPACE hold it.

At the end: message 0x19 when the key is not complete, 0x1A when it is and the clock is at 0, 0x1B when Dan is home. After 0x1B the ship flies again, a count goes from five to one, and the asteroid bursts. Then GAME OVER is written 256 times. A score over one of the five best asks for a name of 16 letters.

## Faults

- The shot of a Treen or of Dan with a look that is not in 0xC226 prints a number on the panel. No look that can fire is missing there.
- A Treen that falls too far has Dan caught.
- A person whose head is over the top of the screen is drawn into the map of the room. It needs a place that no door leads to.
- Rooms 0x31, 0x51, 0x8F and 0x90 name objects that are empty, and room 0xD1 takes in an empty room.

## Not used

0xD000 to 0xD0FF has 64 small numbers that no code reads. 0xBD22 to 0xBD34 is a routine that nothing calls. The ranges named `free` in `map.json` are zeros or have no use.
