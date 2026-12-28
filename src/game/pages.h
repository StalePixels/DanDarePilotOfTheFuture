/* The RAM of the game, in 8K pages. src/spooge.h has those of the start-up.
 *
 *   18 to 23   Layer 2, one of two pictures
 *   31         what is behind: walls and sky, in cells
 *   32 to 37   code banks rules, view, flow (banks.mk)
 *   48 to 52   the original from 0x6400 to 0xFFFF. The rules change its rooms in 48 and 49
 *   54 to 59   the tiles: 54 set A, 56 set B, 58 the font's. 64 bytes each, 128 in a page
 *   60 to 65   the people as SPO/OGE makes them. Not used after the start
 *   66 to 71   Layer 2, the other picture
 *   72 to 82   the people cut for sprites: 5 pictures in a page, 6 patterns each
 *
 * In play the CPU sees: 0x0000 and 0x2000 a page of Layer 2 and a page to read from,
 * 0x4000 to 0x7FFF the rooms while the rules run, 0x8000 main memory, 0xC000 a code bank. */
#ifndef PAGES_H
#define PAGES_H

#define BANK_RULES  16
#define BANK_VIEW   17
#define BANK_FLOW   18

#define PAGE_L2     18
#define PAGE_BEHIND 31
#define PAGE_ORIG   48
#define PAGE_TILES  54
#define PAGE_L2_B   66
#define PAGE_PEOPLE 72
#define IN_PAGE     5               /* pictures in a page of people */
#define LOOK_BYTES  1536

#endif
