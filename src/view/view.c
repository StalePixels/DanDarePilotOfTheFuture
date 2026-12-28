/* The way into bank view, and the hardware. */
#include <stdint.h>
#include <arch/zxn.h>
#include <z80.h>

#include "spooge.h"
#include "game/machine.h"
#include "game/pages.h"
#include "rules/rules.h"
#include "view/view.h"
#include "view/inside.h"

uint8_t l2_front = PAGE_L2, l2_draw = PAGE_L2;
uint8_t outside, ago;

/* The colours of Layer 2, as the palette file has them: 8 bits, then the lowest of blue. */
static uint8_t colours_body[512];
static uint8_t *const colours = colours_body;

/* Reads the colours that load_palette wrote to the second palette. */
static void colours_read(void)
{
    uint8_t *p = colours, n = 0;

    ZXN_NEXTREG(0x43, 0x50);
    do {
        ZXN_WRITE_REG(0x40, n);
        *p++ = ZXN_READ_REG(0x41);
        *p++ = ZXN_READ_REG(0x44) & 1;
    } while (++n);
}

static uint8_t dim(uint8_t v, uint8_t level)
{
    return level == 8 ? v : (uint8_t)(v + 8) >> 1;
}

/* Writes a palette of Layer 2. level 8: as it is, 9: brighter. Colours 1 to 127 get
 * the priority bit. */
static void colours_send(uint8_t select, uint8_t level)
{
    const uint8_t *p = colours;
    uint8_t n = 0, v, r, g, b;

    ZXN_WRITE_REG(0x43, select);
    ZXN_WRITE_REG(0x40, 0);
    do {
        v = *p++;
        r = dim(v >> 5, level);
        g = dim(v >> 2 & 7, level);
        b = dim((v & 3) << 1 | *p++, level);
        if (n == 0xE3) {
            r = b = 7;
            g = 0;
        }
        ZXN_WRITE_REG(0x44, r << 5 | g << 2 | b >> 1);
        ZXN_WRITE_REG(0x44, (b & 1) | (n && n < 128 ? 0x80 : 0));
    } while (++n);
}

static void show(void)
{
    l2_front = l2_draw;
    ZXN_WRITE_REG(0x12, l2_front >> 1);
}

static void hidden(void)
{
    l2_draw = l2_front == PAGE_L2 ? PAGE_L2_B : PAGE_L2;
}

static void setup(void)
{
    ZXN_NEXTREG(0x69, 0x00);
    ZXN_NEXTREG(0x68, 0x80);                /* no ULA */
    ZXN_NEXTREG(0x6B, 0x00);                /* no tilemap */
    ZXN_NEXTREG(0x4A, 0x00);
    ZXN_NEXTREG(0x14, 0xE3);
    ZXN_NEXTREG(0x70, 0x00);                /* Layer 2: 256x192, 8 bits */
    ZXN_NEXTREG(0x16, 0x00);
    ZXN_NEXTREG(0x17, 0x00);
    ZXN_NEXTREG(0x71, 0x00);
    colours_read();
    colours_send(0x50, 9);
    colours_send(0x10, 8);
    people_start();
    hidden();
    rect(0, 0, 255, 192, COL_BLACK);
    rect(255, 0, 1, 192, COL_BLACK);
    show();
    ZXN_NEXTREG(0x69, 0x80);
}

/* A picture without the panel. n: 0 dark, 1 under the sky, 2 black, 3 black with a frame. */
static void stage(uint8_t n)
{
    uint16_t at;

    hidden();
    outside = n;
    if (n < 2) {
        for (at = 0; at != 640; ++at)
            cell(at);
        rect(0, 160, 255, 32, COL_BLACK);
        rect(255, 160, 1, 32, COL_BLACK);
    } else {
        rect(0, 0, 255, 192, COL_BLACK);
        rect(255, 0, 1, 192, COL_BLACK);
    }
    if (n == 3) {
        rect(3, 20, 249, 169, COL_SILVER + 6);
        rect(4, 21, 247, 167, COL_BLACK);
        rect(5, 22, 245, 165, COL_SILVER + 3);
        rect(6, 23, 243, 163, COL_BLACK);
    }
    popups_new();
    show();
}

/* Takes the room away, n from 0 to 7: a line of each eight. */
static void wipe(uint8_t n)
{
    uint8_t y;

    for (y = 8 + n; y < 152; y += 8)
        rect(8, y, 240, 1, COL_BLACK);
}

void *view_run(void *request)
{
    uint8_t n = (uint8_t)((uint16_t)request >> 8);

    switch ((uint8_t)(uint16_t)request) {
    case V_START:
        people_cut();
        place_start();
        break;
    case V_SETUP:
        setup();
        break;
    case V_ROOM:
        hidden();
        place_new();
        place_draw();
        panel_draw();
        panel_step();
        popups_new();
        popups_draw();
        show();
        break;
    case V_STAGE:
        stage(n);
        break;
    case V_STEP:
        people_step(n);
        place_step();
        panel_step();
        break;
    case V_FRAME:
        ago = n;
        people_frame();
        break;
    case V_SEND:
        people_send();
        break;
    case V_CLEAR:
        people_clear();
        break;
    case V_SETTLE:
        people_settle();
        break;
    case V_TEXT:
        say(arg_a, arg_b, n);
        break;
    case V_POPUPS:
        if (n)
            popups_new();
        popups_draw();
        break;
    case V_WIPE:
        wipe(n);
        break;
    case V_CLEAN:                   /* rows 6 to 20 */
        rect(8, 48, 240, 120, COL_BLACK);
        break;
    case V_LIGHT:
        ZXN_WRITE_REG(0x43, n ? 0x14 : 0x10);
        break;
    case V_ROWS:
        rainbow(n);
        break;
    case V_SCROLL:
        story_step(n);
        break;
    case V_SHIP:
        ship(n);
        break;
    case V_BLAST:
        blast(n);
        break;
    }
    return 0;
}
