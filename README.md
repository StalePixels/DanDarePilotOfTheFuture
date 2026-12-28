# Dan Dare Enhancer

Dan Dare: Pilot of the Future, the 1986 ZX Spectrum game by the Gang of Five for Virgin Games, as a program of its own for the ZX Spectrum Next. It is the same game: the same rooms, rules, controls, timing, messages and sounds. The pictures have 256 colours, and people, shots and mines are hardware sprites that move on every frame at 50 or 60 Hz. Its start-up is that of [SPO/OGE](https://github.com/StalePixels/SPOOGE).

<img src="docs/screenshots/loading.png" width="256" height="192" alt="The loading screen: Dan Dare and the Mekon"> <img src="docs/screenshots/machine.png" width="256" height="192" alt="Dan and a Treen at the self-destruct system"> <img src="docs/screenshots/ladder.png" width="256" height="192" alt="Dan fires behind a pipe, and a Treen jumps from a platform">

The Mekon's asteroid is on its way to Earth. Find the five parts of the self-destruct key, bring them one at a time to the self-destruct system, and be back at the ship before the clock is at zero.

## Get the game

The game is on SPUN, the Next's package manager: [Dan Dare Enhancer](https://spun.nextbestnetwork.com/catalogue/12m8hj). On a Next with SPUN:

```
.spun get 12m8hj
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/12m8hj/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/dan_dare](https://www.stalepixels.com/dev/spooge/dan_dare/).

## What you need

- A ZX Spectrum Next, with 1 MB or 2 MB.
- `DanDarePilotOfTheFuture.nex`.
- The original tape file, `DANDARE1.TAP`, 47114 bytes. The program reads its pictures, rooms, texts and sounds from it. Put it in the folder of the NEX. When it is not there and the Next is on a WiFi network, the program downloads it at the first start.

You must own the original or be allowed to use it. It belongs to its owners.

## Controls

| What | Keys |
|---|---|
| left, right | O, P |
| jump, or up in a lift | Q |
| crouch, or down in a lift | A |
| fire | SPACE |
| pause, and go on | CAPS SHIFT and SPACE |
| give up | CAPS SHIFT and 3 |

1 on the front page goes to the page of the controls: the keys, a cursor joystick, a Kempston joystick, or an Interface 2 joystick in port 1 or 2. ENTER goes back.

Dan takes energy, ammunition and the parts of the key when he jumps on them. He crushes floor guns the same way.

## Build

You need Docker, git, GNU make and Python 3.9 or later. After a clone, get the framework:

```
git submodule update --init
```

```
make            build/debug/DanDarePilotOfTheFuture.nex
make release    build/release/DanDarePilotOfTheFuture.nex
```

The build does not need the original. The tools for the pictures, the map and the tests read it in `original/`, which git ignores.

## More

- [AGENTS.md](AGENTS.md): how the program works.
- [docs/map.md](docs/map.md): the original, its data and its rules.
- [gfx/README.md](gfx/README.md): pictures and masks.
- [test/README.md](test/README.md): the tests.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).
