# Tests

They need the original in `original/`, Python 3.9 or later and a C compiler (`cc`). Their output goes to `build/test/`.

| Test | What it checks |
|---|---|
| `rules/rules.py [PASSES [SEEDS]]` | The rules, on this computer, beside the original's own code in a small Z80 emulator (`rules/z80.h`). Both get the same keys and random numbers. After each frame every record, the room, shots, mines, things, messages, score and clock must be equal. Mode 0 plays from the start, 1 also goes to rooms at random, 2 also changes the parts of the key, 3 brings parts to their place and leaves the keys alone for a while. A game stops where the original writes over its own map |
| `next/play.py [release\|debug]` | Games on the Next with keys at random, then the same keys in the rules on this computer. The state after each step must be equal. It also says how many frames came late |
| `next/next.py PROBE [SECONDS] [key=value ...]` | One run on the Next with a probe: `look` saves pictures of the start, `walk` starts the game, goes to a room, presses keys and saves pictures |
| `next/speaker.py` | The times of the speaker for a shot on the Next, against those of the original's loop |
| `../tools/map/check.py` | Every item of the map of the original |

The tests on the Next start the NEX from NextZXOS on a copy of the SD card and read its memory through the link map. They need `DANDARE_HARNESS`, the folder of pinesy-harness. `DANDARE_BUILD` is `release` or `debug`. They run with no sound.
