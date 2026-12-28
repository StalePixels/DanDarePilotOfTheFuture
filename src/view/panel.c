/* The panel: the clock, the score, the gun's charge, the energy, and the window with the planet
 * or the Mekon. Rows 20 to 23. */
#include <arch/zxn.h>

#include "rules/rules.h"
#include "game/machine.h"
#include "view/view.h"
#include "view/inside.h"

#define PLANET 0xC2D2
#define FACE   0xC2C4
#define GAUGE  0xC2AF
#define NAME   0xE9         /* and three more tiles: "SCORE:" */

static uint8_t energy_seen, ammo_seen, face_seen, mouth_seen, digits_body[16], blink_seen;
static uint8_t *const digits_seen = digits_body;

static const uint8_t ink[8] = {
    COL_SILVER + 7, COL_SILVER + 7, COL_SILVER + 7, COL_SILVER + 7, COL_SILVER + 6, COL_ROSE + 6, COL_ROSE + 6, COL_ROSE + 6
};

/* The red ground goes from light to dark. */
static uint8_t ground(uint8_t y)
{
    return COL_ENAMEL + 4 - ((y - 160) >> 3);
}

static void digit(uint8_t c, uint8_t col)
{
    letter(c, col, 20, ink, ground(160));
}

static void picture(uint16_t at, uint8_t col, uint8_t row)
{
    uint8_t w = FACT(at), h = FACT(at + 1), x, y;

    at += 2;
    for (y = 0; y != h; ++y)
        for (x = 0; x != w; ++x, ++at)
            font_tile(FACT(at), col + x, row + y);
}

static void energy_column(uint8_t n)
{
    uint8_t c = n < 26 ? COL_ROSE : n < 52 ? COL_BRASS : COL_GREEN, x = 16 + n, on = n < game.energy;

    if (!on)
        c = 0;
    rect(x, 178, 1, 1, on ? c + 7 : COL_ENAMEL);
    rect(x, 179, 1, 2, on ? c + 6 : COL_ENAMEL);
    rect(x, 181, 1, 1, on ? c + 4 : COL_ENAMEL);
}

static void gauge(void)
{
    uint8_t x = 16 + game.ammo + 3;

    picture(GAUGE, 2, 21);
    if (game.blink & 0x80) {
        rect(x - 1, 169, 3, 1, COL_ENAMEL + 5);
        rect(x, 170, 1, 3, COL_ENAMEL + 4);
    }
}

static void mouth(void)
{
    uint8_t n = game.frame & 8 ? 1 : 0;

    if (n == mouth_seen)
        return;
    mouth_seen = n;
    font_tile(n ? 0xE1 : 0xE4, 28, 22);
    font_tile(n ? 0xE2 : 0xE5, 29, 22);
}

/* A picture that does not come in yet: bars that run. */
static void noise(void)
{
    uint8_t y, x, *p, v = game.frame * 3;

    for (y = 160; y != 184; ++y) {
        ZXN_WRITE_MMU0(l2_draw + 5);
        p = (uint8_t *)((uint16_t)(y & 31) << 8 | 216);
        for (x = 0; x != 32; ++x)
            *p++ = (uint8_t)(x + y + v) & 4 ? COL_STEEL + 4 : COL_DECK + 1 + ((x ^ y ^ v) & 1);
    }
}

void panel_draw(void)
{
    uint8_t x, y;

    for (x = 0; x != 32; ++x)
        for (y = 20; y != 24; ++y)
            font_tile(0, x, y);
    for (y = 160; y != 184; ++y)
        rect(8, y, 200, 1, ground(y));
    for (y = 20; y != 23; ++y) {
        font_tile(4, 0, y);
        font_tile(0x14, 26, y);
        font_tile(0x15, 31, y);
    }
    font_tile(6, 0, 23);
    for (x = 1; x != 26; ++x)
        font_tile(7, x, 23);
    font_tile(0x16, 26, 23);
    for (x = 27; x != 31; ++x)
        font_tile(0x17, x, 23);
    font_tile(0x18, 31, 23);
    rect(15, 177, 106, 6, COL_BLACK);
    picture(PLANET, 27, 20);
    for (x = 0; x != 4; ++x)
        letter(NAME + x, 15 + x, 20, ink, ground(160));
    for (x = 0; x != 104; ++x)
        energy_column(x);
    energy_seen = game.energy;
    for (x = 0; x != 16; ++x)
        digits_seen[x] = 0;
    ammo_seen = 0xFF;
    face_seen = 0;
    mouth_seen = 2;
}

static uint8_t *d_at;
static uint8_t d_col;

static void put(uint8_t c)
{
    if (*d_at != c) {
        *d_at = c;
        digit(c, d_col);
    }
    ++d_at;
    ++d_col;
}

static void pair(uint8_t v)
{
    put(48 + (v >> 4));
    put(48 + (v & 15));
}

void panel_step(void)
{
    uint8_t n, v, c, lead;

    while (energy_seen != game.energy) {
        if (energy_seen < game.energy)
            energy_column(energy_seen++);
        else
            energy_column(--energy_seen);
    }
    if (ammo_seen != game.ammo || blink_seen != (game.blink & 0x80)) {
        ammo_seen = game.ammo;
        blink_seen = game.blink & 0x80;
        gauge();
    }
    d_at = digits_seen;
    d_col = 2;
    pair(game.hours);
    put(':');
    pair(game.minutes);
    put(':');
    pair(game.seconds);
    d_col = 19;
    for (lead = 1, n = 0; n != 6; ++n) {
        v = game.score[n >> 1];
        c = n & 1 ? v & 15 : v >> 4;
        if (c)
            lead = 0;
        if (!lead || n == 5)
            put(48 + c);
    }
    switch (game.face) {
    case 0:
        if (face_seen) {
            face_seen = 0;
            picture(PLANET, 27, 20);
        }
        break;
    case 1:
    case 4:
        face_seen = 1;
        noise();
        break;
    default:
        if (face_seen != 2) {
            face_seen = 2;
            mouth_seen = 2;
            picture(FACE, 27, 20);
        }
        if (game.face == 2)
            mouth();
    }
}
