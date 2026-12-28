/* The room: Layer 2, in cells of 8 x 8. A cell is what is behind, and over it the tile. A 0 in
 * a tile shows what is behind. The colours 1 to 127 have the priority bit, so they are over
 * the people. */
#include <string.h>
#include <arch/zxn.h>

#include "rules/rules.h"
#include "game/machine.h"
#include "game/pages.h"
#include "view/view.h"
#include "view/inside.h"

/* What is behind: walls (4 columns, 5 rows), the sky (a cell for each row), the dark, black. */
#define B_WALL  0
#define B_SKY   20
#define B_DARK  40
#define B_BLACK 41
/* They are at the start of PAGE_BEHIND, 64 bytes each. */
/* The first line of each colour of the sky. Under the last is the ground. */
static const uint8_t sky_body[9] = { 0, 40, 64, 84, 100, 112, 122, 130, 255 };
/* WORKAROUND(z88dk #3217): z80asm warns "integer range" for an index into an array of a 16K
 * bank, so each has a pointer to it. The plain form has none. */
static const uint8_t *sky = sky_body;
/* Rooms under the sky. */
static const uint8_t open_rooms[] = { 0x0E, 0x0F, 0x10, 0x11, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x4C, 0x4D, 0 };

/* What moves in a room. */
#define MOVERS 48
typedef struct {
    uint8_t kind;                   /* 1 goes up, 2 down, 3 a lift's lamp, 4 a lamp, 5 a console of the key */
    uint16_t at;
} mover_t;
static mover_t movers_body[MOVERS];
static mover_t *const movers = movers_body;
static uint8_t movers_n, parts_seen, clock;
static uint8_t cell_body[64];
static uint8_t *const cell_buf = cell_body;

static void block(uint8_t n, uint8_t x0, uint8_t y0)
{
    uint8_t *p = FROM((uint16_t)n * 64);
    uint8_t x, y, c, k;

    for (y = y0; y != (uint8_t)(y0 + 8); ++y)
        for (x = x0; x != (uint8_t)(x0 + 8); ++x) {
            if (n < B_SKY) {        /* panels of 32 x 40 with a seam */
                c = (uint8_t)(COL_WALL + 6);
                if (!x || y == 39)
                    c = (uint8_t)(COL_WALL + 5);
            } else if (n < B_DARK) {
                for (k = 0; y >= sky[k + 1]; ++k)
                    ;
                c = COL_SKY + k;
                if (k == 7)
                    c = (uint8_t)(COL_SKY + 1);
            } else
                c = n == B_DARK ? (uint8_t)(COL_WALL + 1) : COL_BLACK;
            *p++ = c;
        }
}

void place_start(void)
{
    uint8_t x, y;

    ZXN_WRITE_MMU1(PAGE_BEHIND);
    for (y = 0; y != 5; ++y)
        for (x = 0; x != 4; ++x)
            block(B_WALL + y * 4 + x, x << 3, y << 3);
    for (y = 0; y != 20; ++y)
        block(B_SKY + y, 0, y << 3);
    block(B_DARK, 0, 0);
    block(B_BLACK, 0, 0);
}

/* Tiles 0 to 7 have no picture. Their paper says whether they are a wall. */
static uint8_t is_wall(uint8_t t, uint8_t f)
{
    return f & SET_B ? t == 3 : t == 1 || t == 5;
}

static uint8_t *l2_cell;

static void at_cell(uint16_t at)
{
    uint8_t row = (uint8_t)(at >> 5), col = (uint8_t)at & 31;

    L2_ROW(row);
    l2_cell = L2_AT(row, col);
}

/* Puts what is behind a cell there. */
void backdrop(uint16_t at)
{
    uint8_t row = (uint8_t)(at >> 5), col = (uint8_t)at & 31, n;

    if (!row || row >= 19 || !col || col == 31)
        n = B_BLACK;
    else if (tiles[at] < 8 && is_wall(tiles[at], flags[at]))
        n = B_WALL + (uint8_t)((row + 4) % 5) * 4 + ((col - 1) & 3);
    else
        n = outside ? B_SKY + row : B_DARK;
    at_cell(at);
    ZXN_WRITE_MMU1(PAGE_BEHIND);
    blit_copy(FROM((uint16_t)n * 64), l2_cell);
}

static const uint8_t *tile_at(uint16_t at)
{
    uint8_t t = tiles[at], f = flags[at];

    ZXN_WRITE_MMU1(PAGE_TILES + (f & FONT ? 4 : f & SET_B ? 2 : 0) + (t >> 7));
    return FROM((uint16_t)(t & 127) << 6);
}

void cell(uint16_t at)
{
    backdrop(at);
    if (tiles[at] >= 8)
        blit_over(tile_at(at), l2_cell);
}

void font_tile(uint8_t t, uint8_t col, uint8_t row)
{
    ZXN_WRITE_MMU1(PAGE_TILES + 4 + (t >> 7));
    L2_ROW(row);
    blit_copy(FROM((uint16_t)(t & 127) << 6), L2_AT(row, col));
}

void font_over(uint8_t t, uint8_t col, uint8_t row)
{
    const uint8_t *from = FROM((uint16_t)(t & 127) << 6);
    uint8_t n, *to = cell_buf;

    ZXN_WRITE_MMU1(PAGE_TILES + 4 + (t >> 7));
    for (n = 64; n; --n, ++from)
        *to++ = *from == COL_BLACK ? 0 : *from;
    backdrop((uint16_t)row << 5 | col);
    blit_over(cell_buf, l2_cell);
}

static void mover(uint8_t kind, uint16_t at)
{
    if (movers_n == MOVERS)
        return;
    movers[movers_n].kind = kind;
    movers[movers_n].at = at;
    ++movers_n;
}

/* The consoles of the parts that are in their places are lit. */
static void consoles(void)
{
    uint8_t n;
    uint16_t at = 0xC2F2;

    parts_seen = game.parts;
    if (game.room != 0x8F)
        return;
    for (n = 0; n != parts_seen && n != 5; ++n, at += 3)
        mover(FACT(at) & 31, FACT(at + 1) | (uint16_t)FACT(at + 2) << 8);
}

void place_new(void)
{
    uint16_t at;
    const uint8_t *p;

    outside = 0;
    for (p = open_rooms; *p; ++p)
        if (*p == game.room)
            outside = 1;
    movers_n = 0;
    for (at = 0; at != 640; ++at)
        if (tiles[at] >= 0xFC)
            mover((uint8_t)-tiles[at], at);
    consoles();
}

void place_draw(void)
{
    uint16_t at;

    for (at = 0; at != 640; ++at)
        cell(at);
}

/* A tile with other colours, or rolled by some lines. */
static void special(uint16_t at, uint8_t roll, uint8_t colour)
{
    const uint8_t *from = tile_at(at);
    uint8_t n, v, *to = cell_buf;

    from += roll << 3;
    for (n = 0; n != 64; ++n) {
        if (n == (uint8_t)(64 - (roll << 3)))
            from -= 64;
        v = *from++;
        if (colour && v > 1)
            v = colour + (v & 7);
        *to++ = v;
    }
    backdrop(at);
    blit_over(cell_buf, l2_cell);
}

static uint8_t in_popup(uint16_t at)
{
    uint8_t n;
    uint16_t d;
    popup_t *p = popups;

    for (n = 0; n != POPUPS; ++n, ++p) {
        if (p->phase != 2)
            continue;
        d = at - p->at;
        if (d < (uint16_t)(FACT(p->text + 1) + 2) << 5 && (uint8_t)(d & 31) < FACT(p->text) + 2)
            return 1;
    }
    return 0;
}

static void move(mover_t *m)
{
    uint8_t n = clock >> 2;
    uint16_t at = m->at;

    if (in_popup(at))
        return;
    switch (m->kind) {
    case 1:
        special(at, n & 7, 0);
        break;
    case 2:
        special(at, -n & 7, 0);
        break;
    case 3:                         /* two lamps, one over the other */
        if (game.lift & 1) {
            special(at, 0, n & 1 ? COL_ROSE : COL_ENAMEL);
            special(at + 32, 0, n & 1 ? COL_ENAMEL : COL_ROSE);
        } else {
            special(at, 0, 0);
            special(at + 32, 0, 0);
        }
        break;
    case 4:
        special(at, 0, n & 1 ? COL_BRASS : COL_ENAMEL);
        break;
    case 5:
        n = COL_STEEL + (n % 7) * 8;
        special(at, 0, n);
        special(at + 1, 0, n);
        special(at + 32, 0, n);
        special(at + 33, 0, n);
        break;
    }
}

void place_step(void)
{
    mover_t *m = movers;
    uint8_t n, r, c;
    dirty_t *d = dirty;

    for (; dirty_n; --dirty_n, ++d)
        for (r = 0; r != d->rows; ++r)
            for (c = 0; c != d->cols; ++c)
                if (!in_popup(d->at + r * 32 + c))
                    cell(d->at + r * 32 + c);
    ++clock;
    if (parts_seen != game.parts)
        consoles();
    /* As in the original, each kind on its own frame of four. */
    for (n = movers_n; n; --n, ++m)
        if (!((clock ^ m->kind) & 3))
            move(m);
}
