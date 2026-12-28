/* Letters of the original's font, in colours of our own, and the messages. */
#include <string.h>
#include <arch/zxn.h>

#include "rules/rules.h"
#include "game/machine.h"
#include "game/pages.h"
#include "view/view.h"
#include "view/inside.h"

#define PAGE_FONT (PAGE_ORIG + 4)       /* 0xF700 is 0x1300 in it */
#define FONT_AT   0x1300

static const uint8_t inks_body[5 * 8] = {
    COL_SILVER + 7, COL_SILVER + 7, COL_SILVER + 7, COL_SILVER + 6, COL_SILVER + 6, COL_SILVER + 5, COL_SILVER + 5, COL_SILVER + 4,
    COL_BRASS + 7, COL_BRASS + 7, COL_BRASS + 6, COL_BRASS + 6, COL_BRASS + 5, COL_BRASS + 5, COL_BRASS + 4, COL_BRASS + 4,
    COL_STEEL + 7, COL_STEEL + 7, COL_STEEL + 6, COL_STEEL + 6, COL_STEEL + 5, COL_STEEL + 5, COL_STEEL + 4, COL_STEEL + 4,
    COL_SILVER + 7, COL_SILVER + 7, COL_SILVER + 7, COL_SILVER + 7, COL_ROSE + 6, COL_ROSE + 6, COL_ROSE + 6, COL_ROSE + 5,
    COL_SILVER + 3, COL_SILVER + 3, COL_SILVER + 3, COL_SILVER + 3, COL_SILVER + 3, COL_SILVER + 3, COL_SILVER + 3, COL_SILVER + 3
};
static const uint8_t papers_body[5] = { COL_BLACK, COL_BLACK, COL_BLACK, COL_ENAMEL + 2, COL_BLACK };
/* WORKAROUND(z88dk #3217): z80asm warns "integer range" for an index into an array of a 16K
 * bank, so each has a pointer to it. The plain form has none. */
static const uint8_t *papers = papers_body;
static const uint8_t *inks = inks_body;
#define INK(style) (inks + 8 * (style))
static const uint8_t ramps[8] = { COL_DECK, COL_STEEL, COL_GREEN, COL_BRASS, COL_ENAMEL, COL_ROSE, COL_SILVER, COL_STEEL };

void letter(uint8_t c, uint8_t col, uint8_t row, const uint8_t *ink, uint8_t paper)
{
    ZXN_WRITE_MMU1(PAGE_FONT);
    L2_ROW(row);
    blit_letter(FROM(FONT_AT + ((uint16_t)c << 3)), L2_AT(row, col), ink, paper);
}

/* text_buf, to its 0. A 0x24 ends a text of the original. */
void say(uint8_t col, uint8_t row, uint8_t style)
{
    const uint8_t *p = text_buf;

    for (; *p && *p != 0x24; ++p, ++col)
        letter(*p, col, row, INK(style), papers[style]);
}

void rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour)
{
    for (; h; --h, ++y) {
        ZXN_WRITE_MMU0(l2_draw + (y >> 5));
        memset((uint8_t *)((uint16_t)(y & 31) << 8 | x), colour, w);
    }
}

/* --- messages --------------------------------------------------------------*/

typedef struct {
    uint8_t shown;
    uint16_t at;
    uint8_t w, h;
} on_t;
static on_t on_body[POPUPS];
static on_t *on = on_body;

void popups_new(void)
{
    on_t *o = on;
    uint8_t n;

    for (n = POPUPS; n; --n, ++o)
        o->shown = 0;
}

/* The three lines of the name of the game go from pale to deep gold. */
static uint8_t logo_body[8];
static uint8_t *logo_ink = logo_body;

/* A line round a box: one colour for the top and the left, one for the others. */
static void ring(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t lit, uint8_t dark)
{
    rect(x, y + h - 1, w, 1, dark);
    rect(x + w - 1, y, 1, h, dark);
    rect(x, y, w, 1, lit);
    rect(x, y, 1, h, lit);
}

static void popup_draw(popup_t *p)
{
    uint8_t w = FACT(p->text), h = FACT(p->text + 1), row = (uint8_t)(p->at >> 5), col = (uint8_t)p->at & 31;
    uint8_t x = col << 3, y = row << 3, wide = (w + 2) << 3, high = (h + 2) << 3;
    uint8_t ground, edge, k, r, c;
    const uint8_t *ink = INK(T_WHITE);
    uint16_t at = p->text + 2;
    uint8_t look = p->look & 0x3F;

    ground = COL_DECK + 2;
    edge = COL_SILVER;
    if (look == 0x29) {             /* the name of the game */
        ground = COL_ENAMEL + 1;
        edge = COL_BRASS;
    } else if (look != 0x38) {      /* the end of a game: many colours */
        k = ramps[look & 7];
        ground = k + 2;
        edge = k;
    }
    --wide;                         /* 32 characters are 256 pixels */
    ring(x, y, wide, high, COL_BLACK, COL_BLACK);
    ring(x + 1, y + 1, wide - 2, high - 2, edge + 7, edge + 4);
    ring(x + 2, y + 2, wide - 4, high - 4, edge + 4, edge + 4);
    ring(x + 3, y + 3, wide - 6, high - 6, edge + 2, ground);
    rect(x + 4, y + 4, wide - 8, high - 8, ground);
    for (r = 0; r != h; ++r)
        for (c = 0; c != w; ++c) {
            if (look == 0x29) {
                for (k = 0; k != 8; ++k)
                    logo_ink[k] = COL_BRASS + 7 - ((r * 8 + k) * 5 >> 5);
                ink = logo_ink;
            }
            letter(FACT(at), col + 1 + c, row + 1 + r, ink, 0);
            ++at;
        }
}

static void popup_clear(uint16_t at, uint8_t w, uint8_t h)
{
    uint8_t c;

    for (h += 2; h; --h, at += 32)
        for (c = 0; c != w + 2 && ((uint8_t)at & 31) + c < 32; ++c)
            if (at + c < 640)
                cell(at + c);
}

/* Shows what the rules say, and takes away what is over. */
void popups_draw(void)
{
    uint8_t n;
    popup_t *p = popups;
    on_t *o = on;

    for (n = POPUPS; n; --n, ++p, ++o)
        if (p->phase != 2 && o->shown) {
            popup_clear(o->at, o->w, o->h);
            popups_new();               /* the other one can have been under it */
        }
    for (n = POPUPS, p = popups, o = on; n; --n, ++p, ++o)
        if (p->phase == 2 && !o->shown) {
            o->shown = 1;
            o->at = p->at;
            o->w = FACT(p->text);
            o->h = FACT(p->text + 1);
            popup_draw(p);
        }
}

/* --- the first pages -------------------------------------------------------*/

/* Rows 6 to 20 of the front page have letters of white: each row takes a colour that moves on.
 * Only the letters' own colours change, 8 lines at a time. */
void rainbow(uint8_t n)
{
    uint8_t row = n & 15, y, x, v, k, *p;

    if (row > 14)
        return;
    k = ramps[(row + (n >> 4)) & 7];
    for (y = 0; y != 8; ++y) {
        L2_ROW(row + 6);
        p = L2_AT(row + 6, 1) + ((uint16_t)y << 8);
        for (x = 240; x; --x, ++p) {
            v = *p;
            if (v >= COL_STEEL && v < 128)
                *p = k + 7 - (y >> 1);
        }
    }
}

/* The line of text at the bottom: 4 pixels to the left, in lines 176 to 183. */
static uint8_t story_body[8];
static uint8_t *story_bits = story_body;

void story_step(uint8_t c)
{
    uint8_t y, x, b, *p, *q;

    if (c != 0xFF) {
        ZXN_WRITE_MMU1(PAGE_FONT);
        for (y = 0; y != 8; ++y)
            story_bits[y] = FROM(FONT_AT + ((uint16_t)c << 3))[y];
    }
    ZXN_WRITE_MMU0(l2_draw + 5);
    for (y = 0; y != 8; ++y) {
        p = (uint8_t *)((uint16_t)(16 + y) << 8 | 8);
        q = p + 4;
        x = 236;
        do
            *p++ = *q++;
        while (--x);
        b = story_bits[y];
        story_bits[y] = b << 4;
        for (x = 4; x; --x, b <<= 1)
            *p++ = b & 0x80 ? INK(T_CYAN)[y] : COL_BLACK;
    }
}
