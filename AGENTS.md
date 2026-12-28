# DanDarePilotOfTheFuture

A NEX program for the ZX Spectrum Next, written in C for z88dk with zsdcc. It uses
the framework at `lib/gitinit2gameshit` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/DanDarePilotOfTheFuture.nex`. `make release` builds `build/release/DanDarePilotOfTheFuture.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours, and the place of the loading screen.
  `tools/config.py` checks it and writes `src/config.h`.
- A `.z80` file is unpacked to RAM at start-up, from its `page` in `game.cfg` on.
  A place in it is a place in the unpacked memory, in every table, tool and call.
  `tools/originals.py` gives the tools those bytes.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h` or `src/disk/regions.h`: `make`
writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `gfx/pictures.json` gives out the pages that
the original's data and pictures use, and `game.cfg` those of a `.z80`.
`src/spooge.h` has the ones below.

## How this game works

`docs/map.md` describes the original. This program has none of its code. It plays its data.

### The files

| Path | Where it runs | What it is |
|---|---|---|
| `src/rules/rules.c` | bank 16 | the rules. They change the state in `rules.h` and never touch the screen or the speaker |
| `src/rules/bank.c` | bank 16 | the way in, and the random numbers in place of the refresh register |
| `src/view/` | bank 17 | what the player sees. It reads the state and never changes it: `place.c` the room, `people.c` sprites, `text.c` letters and messages, `panel.c`, `scenes.c` the flight and the end, `view.c` the way in, palettes, `blit.asm` cells of 8 x 8 |
| `src/flow/flow.c` | bank 18 | the load, the front page, the loop of a game, the endings, the best scores |
| `src/game/state.c` | main memory | the state |
| `src/game/machine.c`, `sound.asm` | main memory | the interrupt, keys, the speaker, and the ways into the banks |
| `src/game/pages.h` | | the plan of the RAM |

`rules_do` and `view_do` in `machine.h` call the banks. An argument that does not fit goes in `arg_a`, `arg_b`, `arg_w` or `text_buf`.

### Time

- A pass of the original is three frames, and `rules_step` does one of them. Its three parts are those between the HALTs of the original. `rules_tick` is the clock, after each step.
- `play` in `flow.c` counts 1/300 s: a frame has 6 at 50 Hz and 5 at 60 Hz, and a step takes 6. So the rules run at 50 steps a second on both.
- A body goes from its last place to the new one in the three frames of a pass (`people.c`). The place of a body is that of its head, because the pictures of a walk have the body at other places in their columns.
- After the start of a frame, `V_SEND` sends the sprites that `V_FRAME` made in the frame before. So the sprites change while the beam is under the play area.

### The picture

- Layer 2 has two pictures. A new room is drawn in the hidden one, then it shows. In a room, only cells that change are drawn, in the picture that shows.
- A cell is what is behind (`behind` in `place.c`: wall panels, sky, dark), and over it the tile. A 0 in a tile shows what is behind.
- Colours 1 to 127 of Layer 2 get the priority bit, so they are over the sprites. Colours 128 and up are behind them. The original hides a person in whole cells. Here the walls and all that is blue are behind people, and what is in front hides them by its own pixels.
- The people are cut into patterns once, at the start: 6 patterns of 16 x 16 for a picture. Three bodies have two sets of patterns each. A new look goes to the set that does not show.
- `tools/art/` paints everything: `palette.py` has all colours, `tiles.py` the rooms, `people.py`, `loading.py`. After a change there, run the program, then `tools/masks.py palette SET PNG`, `tools/masks.py make GROUP`, and `make`. `tools/tables.py` writes `gfx/pictures.json`.

### Sound

A sound of the original is five numbers. `sound_step` turns them into times between two changes of the speaker, and the CTC keeps the times by interrupt (`sound.asm`). The game goes on while a sound plays. The original stops.

### Rules for a change

- After a change in `src/rules/`, run `test/rules/rules.py`. The state must stay equal to the original's.
- Nothing reads the card after the load. `rules_do` maps the rooms at 0x4000 to 0x7FFF, and the view maps its pages at 0x0000 and 0x2000, so a call that needs NextZXOS works only before `machine_on`.
- No text of the original is in the source. Messages are numbers, and texts are addresses.
- `game.seed` is part of the rules. A picture that needs a random number while a game goes on must not take it with `rules_scene`.
