/* The flight to the asteroid, and its end. */
#include <string.h>
#include <arch/zxn.h>

#include "rules/rules.h"
#include "game/machine.h"
#include "game/pages.h"
#include "view/view.h"
#include "view/inside.h"

#define SHIP 0xC29D

/* The ground under the ship: rows 17 and 18, 4 kinds of tiles. It goes 8 pixels a frame. */
static void ground_step(void)
{
    uint8_t y, *p, k, t = rules_scene() & 3;
    const uint8_t *from;

    t = 0xA4 + (t ? t - 1 : 0);
    for (y = 0; y != 16; ++y) {
        ZXN_WRITE_MMU0(l2_draw + 4);
        p = (uint8_t *)((uint16_t)(8 + y) << 8 | 8);
        memcpy(p, p + 8, 232);
        k = y & 8 ? t + 0x20 : t;
        ZXN_WRITE_MMU1(PAGE_TILES + 5);
        from = FROM((uint16_t)(k & 127) << 6 | (y & 7) << 3);
        for (p += 232, k = 8; k; --k, ++from)
            *p++ = *from == COL_BLACK ? COL_SKY + 1 : *from;
    }
}

void ship(uint8_t n)
{
    static uint8_t t;
    uint8_t x, y;

    if (!n) {
        for (x = 0; x != 30; ++x)
            ground_step();
        for (y = 0; y != 2; ++y)
            for (x = 0; x != 8; ++x)
                font_over(FACT(SHIP + 2 + y * 8 + x), 12 + x, 12 + y);
        t = 0;
        return;
    }
    ground_step();
    if (++t & 1)
        return;
    x = t & 2 ? 0xA7 : 0x85;        /* the fire of the engine */
    font_over(x, 12, 13);
    font_over(x + 1, 13, 13);
}

/* --- the end of the asteroid -----------------------------------------------*/

#define BITS_N 200
typedef struct {
    int16_t x, y;                   /* 1/16 of a pixel */
    int8_t dx, dy;
    uint8_t colour;
} bit_t;
static bit_t bits_body[BITS_N];
static bit_t *const bits = bits_body;
static uint8_t blast_time;

static void dot(int16_t x, int16_t y, uint8_t c)
{
    uint8_t px, py;

    if (x < 8 * 16 || x >= 248 * 16 || y < 8 * 16 || y >= 184 * 16)
        return;
    px = (uint8_t)(x >> 4);
    py = (uint8_t)(y >> 4);
    ZXN_WRITE_MMU0(l2_draw + (py >> 5));
    *(uint8_t *)((uint16_t)(py & 31) << 8 | px) = c;
}

void blast(uint8_t n)
{
    static const uint8_t burn[8] = { COL_ENAMEL + 2, COL_ENAMEL + 3, COL_ENAMEL + 5, COL_BRASS + 4, COL_BRASS + 5, COL_BRASS + 6, COL_BRASS + 7, COL_SILVER + 7 };
    bit_t *b = bits;
    uint8_t k, a, s;

    switch (n) {
    case 0:                         /* the asteroid, in the middle */
        font_tile(0xAB, 15, 11);
        font_tile(0xAC, 16, 11);
        font_tile(0xCB, 15, 12);
        font_tile(0xCC, 16, 12);
        return;
    case 1:
        rect(120, 88, 16, 16, COL_BLACK);
        for (k = 0; k != BITS_N; ++k, ++b) {
            /* The way of each: a corner of a square at random, made shorter to be round. */
            do {
                a = rules_scene();
                s = rules_scene();
                b->dx = (int8_t)a >> 1;
                b->dy = (int8_t)s >> 1;
            } while ((int16_t)b->dx * b->dx + (int16_t)b->dy * b->dy > 3600);
            b->x = 128 * 16;
            b->y = 96 * 16;
            b->colour = rules_scene() & 7;
        }
        blast_time = 0;
        return;
    }
    ++blast_time;
    for (k = 0; k != BITS_N; ++k, ++b) {
        dot(b->x, b->y, COL_BLACK);
        b->x += b->dx;
        b->y += b->dy;
        a = blast_time >> 4;
        if (b->colour >= a)
            dot(b->x, b->y, burn[b->colour - a]);
    }
}
