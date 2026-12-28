/* From the load to the front page, the game and its end, again and again. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <z80.h>

#include "spooge.h"
#include "game/machine.h"
#include "game/pages.h"
#include "rules/rules.h"
#include "view/view.h"

/* The original's texts of the pages, 0xC863 to 0xCA76, and its story. An address is the original's. */
static uint8_t texts_body[LEN_TEXTS];
/* WORKAROUND(z88dk #3217): z80asm warns "integer range" for an index into an array of a 16K
 * bank, so each has a pointer to it. The plain form has none. */
static uint8_t *const texts = texts_body;
#define TEXT(a) texts[(a) - 0xC863u]
static uint8_t story_body[LEN_STORY];
static uint8_t *const story = story_body;

#define BEST_TITLE 0xC863
#define NEW_TITLE  0xC872
#define NEW_SCORE  0xC891
#define LETTERS    0xC8A7
#define BEST       0xC8C8           /* five times 20 letters and 3 bytes of score */
#define BEST_SIZE  23
#define FRONT_PAGE 0xC93B           /* a count, then texts */
#define KEYS_PAGE  0xC9BD
#define NAME_SIZE  16

/* Messages with a number: docs/map.md. */
#define M_OVER     4
#define M_ASLEEP   12
#define M_LOGO     13
#define M_FLIGHT   0x13
#define M_DIGBY    0x14
#define M_LOST     0x1A
#define M_HOME     0x1B
#define M_ESCAPE   0x1C
#define M_COUNT    0x1E             /* FIVE, and four more */
#define LOOK_BOX   0xF8
#define LOOK_LOGO  0xE9

/* --- small things ----------------------------------------------------------*/

static void frames_wait(uint8_t n)
{
    for (; n; --n) {
        frame_wait();
        sound_step();
        ++game.frame;
    }
}

/* A text: row and column, letters, and 0x24. Gives the address after it. */
static uint16_t text_put(uint16_t at, uint8_t style)
{
    uint16_t place = TEXT(at) | (uint16_t)TEXT(at + 1) << 8;
    uint8_t n = 0;

    for (at += 2; TEXT(at) != 0x24 && n != 39; ++at)
        text_buf[n++] = TEXT(at);
    text_buf[n] = 0;
    arg_a = (uint8_t)place & 31;
    arg_b = (uint8_t)(place >> 5);
    view_do(V_TEXT, style);
    return at + 1;
}

static void page_put(uint16_t at, uint8_t style)
{
    uint8_t n = TEXT(at);

    for (++at; n; --n)
        at = text_put(at, style);
}

static void score_put(const uint8_t *s, uint8_t col, uint8_t row, uint8_t style)
{
    uint8_t n;

    for (n = 0; n != 6; ++n)
        text_buf[n] = 48 + (n & 1 ? s[n >> 1] & 15 : s[n >> 1] >> 4);
    text_buf[6] = 0;
    arg_a = col;
    arg_b = row;
    view_do(V_TEXT, style);
}

static void popup(uint8_t message, uint16_t at, uint8_t look)
{
    arg_a = message;
    arg_w = at;
    arg_b = look;
    rules_do(R_POPUP);
    view_do(V_POPUPS, 1);
}

/* A message in one of the two corners at the top. */
static void corner(uint8_t message)
{
    popup(message, frames & 1 ? 31 : 0, LOOK_BOX);
}

/* --- the front page --------------------------------------------------------*/

static uint8_t story_at, story_half;
static uint8_t story_high;

static void story_go(void)
{
    uint8_t c = 0xFF;
    uint16_t at = story_at | (uint16_t)story_high << 8;

    if (!story_half) {
        c = story[at];
        if (c == 0x24) {
            at = 0;
            c = story[0];
        }
        ++at;
        story_at = (uint8_t)at;
        story_high = (uint8_t)(at >> 8);
    }
    story_half ^= 1;
    view_do(V_SCROLL, c);
}

static void best_put(void)
{
    uint8_t n, k, row = 10;
    uint16_t at = BEST;

    text_put(BEST_TITLE, T_WHITE);
    for (n = 5; n; --n, row += 2, at += BEST_SIZE) {
        for (k = 0; k != 20; ++k)
            text_buf[k] = TEXT(at + k);
        text_buf[20] = 0;
        arg_a = 3;
        arg_b = row;
        view_do(V_TEXT, T_WHITE);
        score_put(&TEXT(at + 20), 23, row, T_WHITE);
    }
}

/* The five ways to play. The line of the one in use is gold. */
static void controls_page(void)
{
    static const uint8_t rows[5] = { 9, 11, 13, 15, 17 };
    uint8_t shown = 0xFF, k, n;
    uint16_t at, line[7];

    view_do(V_CLEAN, 0);
    at = KEYS_PAGE + 1;
    for (n = 0; n != 7; ++n) {
        line[n] = at;
        at = text_put(at, T_WHITE);
    }
    while (key_row(ROW_1))
        frames_wait(1);
    for (;;) {
        frames_wait(1);
        story_go();
        if (shown != controls) {
            if (shown != 0xFF)
                text_put(line[1 + shown], T_WHITE);
            shown = controls;
            text_put(line[1 + shown], T_GOLD);
        }
        if (key_row(ROW_ENTER) & 1)
            break;
        k = key_row(ROW_1);
        for (n = 0; n != 5; ++n)
            if (k == 1 << n)
                controls = n;
    }
}

static void front_page(void)
{
    uint8_t page = 0, left = 0, moves = 0, n;

    sound_off();
    view_do(V_CLEAR, 0);
    rules_do(R_OFF);
    view_do(V_STAGE, 3);
    popup(M_LOGO, 7, LOOK_LOGO);
    for (;;) {
        if (!left) {                /* 256 frames for a page */
            view_do(V_CLEAN, 0);
            if (page)
                best_put();
            else
                page_put(FRONT_PAGE, T_WHITE);
            page ^= 1;
        }
        --left;
        frames_wait(1);
        story_go();
        for (n = 3; n; --n)
            view_do(V_ROWS, moves++);
        if (key_row(ROW_1) & 1) {
            controls_page();
            page = left = 0;
        }
        if (keys_read() & C_FIRE)
            return;
    }
}

/* --- the flight ------------------------------------------------------------*/

#define O_FRAME 0
#define O_STARS 0x3C

static void object(uint8_t n, uint16_t at)
{
    arg_a = n;
    arg_w = at;
    rules_do(R_STAGE);
}

static void flight(uint8_t message)
{
    uint8_t n;

    view_do(V_CLEAR, 0);
    object(0xFF, 0);
    object(O_STARS, 0x21);
    object(O_FRAME, 0);
    view_do(V_STAGE, 1);
    view_do(V_SHIP, 0);
    corner(message);
    for (n = 0; n != 200; ++n) {
        frames_wait(1);
        view_do(V_SHIP, 1);
    }
    rules_do(R_OFF);
}

static void alone(uint8_t message, uint8_t time)
{
    view_do(V_CLEAR, 0);
    view_do(V_STAGE, 2);
    corner(message);
    frames_wait(time);
    rules_do(R_OFF);
}

/* --- the game --------------------------------------------------------------*/

static void pause(void)
{
#define BOTH (key_row(ROW_CAPS) & key_row(ROW_SPACE) & 1)
    if (!BOTH)
        return;
    while (BOTH)
        frame_wait();
    while (!BOTH)
        frame_wait();
    while (BOTH)
        frame_wait();
}

/* A view of a room: 1 when it is the way out. */
static uint8_t enter(void)
{
    if (rules_do(R_ENTER) == EV_OVER)
        return 1;
    view_do(V_CLEAR, 0);
    view_do(V_ROOM, 0);
    view_do(V_SETTLE, 0);
    return 0;
}

static uint8_t caught(void)
{
    uint8_t n, k;

    view_do(V_CLEAR, 0);
    for (n = 0; n != 8; ++n) {
        view_do(V_WIPE, n);
        for (k = 3; k; --k) {
            frame_wait();
            rules_do(R_TICK);
        }
    }
    popup(M_ASLEEP, 0, LOOK_BOX);
    rules_do(R_CLOCK);
    for (n = 75; n; --n)
        frame_wait();
    return rules_do(R_CAUGHT) == EV_OVER;
}

/* 0: over, 1: the player gave up. */
static uint8_t play(void)
{
    uint8_t ev, n, now, last, units = 0, lit = 0, light = 0;

    rules_do(R_GAME);
    if (enter())
        return 0;
    last = frames;
    for (;;) {
        now = frames;
        if (now == last) {
            frame_wait();
            now = frames;
        }
        view_do(V_SEND, 0);
        last = now - last;            /* how many frames it took */
        if (last > 1)
            frames_late += last - 1;
        if (last > 4)
            last = 4;
        ev = last;
        for (n = 0; ev; --ev)
            n += frame_units;
        last = now;
        units += n;
        sound_step();
        if (flashes) {              /* the picture blinks: at most ten times */
            if (flashes > 20)
                flashes = 20;
            if (!(--light & 1))
                --flashes;
            view_do(V_LIGHT, light & 2);
            lit = 1;
        } else if (lit) {
            lit = 0;
            view_do(V_LIGHT, 0);
        }
        while (units >= UNITS) {
            units -= UNITS;
            game.keys = keys_read();
            pause();
            if (key_row(ROW_1) & 4 && key_row(ROW_CAPS) & 1)
                return 1;
            ev = rules_do(R_STEP);
            for (n = 0; n != noise_n; ++n)
                sound_add(noises[n]);
            noise_n = 0;
            ++steps_done;
            if (ev == EV_OVER)
                return 0;
            if (ev == EV_CAUGHT) {
                if (caught())
                    return 0;
                ev = EV_ROOM;
            }
            if (ev == EV_ROOM) {
                if (enter())
                    return 0;
                last = frames;
                units = 0;
                break;
            }
            view_do(V_STEP, game_phase ? game_phase - 1 : 3);
            if (!game_phase)
                view_do(V_POPUPS, 0);
            rules_do(R_TICK);
        }
        view_do(V_FRAME, frame_units);
    }
}

/* --- the end ---------------------------------------------------------------*/

static void explosion(void)
{
    uint8_t n;

    view_do(V_STAGE, 2);
    view_do(V_BLAST, 0);
    for (n = 0; n != 5; ++n) {
        popup(M_COUNT + n, 0, LOOK_BOX);
        frames_wait(50);
        rules_do(R_OFF);
    }
    view_do(V_STAGE, 2);
    view_do(V_BLAST, 0);
    view_do(V_LIGHT, 1);
    frames_wait(2);
    view_do(V_LIGHT, 0);
    view_do(V_BLAST, 1);
    for (n = 0; n != 140; ++n) {
        frames_wait(1);
        view_do(V_BLAST, 2);
    }
}

static void ending(void)
{
    uint8_t m = rules_do(R_ENDING), n;

    view_do(V_CLEAR, 0);
    sound_off();
    if (m == M_HOME) {
        flight(M_ESCAPE);
        explosion();
    } else if (m == M_LOST)
        for (n = 0; n != 10; ++n) {
            view_do(V_LIGHT, 1);
            frames_wait((rules_scene() & 7) + 1);
            view_do(V_LIGHT, 0);
            frames_wait((rules_scene() & 7) + 1);
        }
    alone(m, 250);
}

static void game_over(void)
{
    uint8_t n = 0, r, c;

    view_do(V_CLEAR, 0);
    view_do(V_LIGHT, 0);
    rules_do(R_OFF);
    object(0xFF, 0);
    object(O_FRAME, 0);
    view_do(V_STAGE, 0);
    do {
        r = rules_scene() & 31;
        if (r >= 19)
            r -= 13;
        c = rules_scene() & 31;
        if (c >= 25)
            c -= 7;
        ++r;
        ++c;
        popup(M_OVER, (uint16_t)r << 5 | c, 0xE0 | (rules_scene() & 7));
        frames_wait(1);
    } while (--n);
    frames_wait(25);
    rules_do(R_OFF);
}

static uint8_t better(uint16_t at)
{
    uint8_t n, v;

    for (n = 0; n != 3; ++n) {
        v = TEXT(at + n);
        if (game.score[n] != v)
            return game.score[n] > v;
    }
    return 0;
}

static void name_put(uint16_t at)
{
    uint8_t n;

    for (n = 0; n != NAME_SIZE; ++n)
        text_buf[n] = TEXT(at + n);
    text_buf[n] = 0;
    arg_a = arg_b = 8;
    view_do(V_TEXT, T_GOLD);
}

static void new_best(void)
{
    uint8_t place, n, k, key, was = 0, wait = 0, at_letter = 0, size = 0;
    uint16_t at = BEST;

    for (place = 0; !better(at + 20); at += BEST_SIZE)
        if (++place == 5)
            return;
    for (n = (4 - place) * BEST_SIZE; n; --n)
        TEXT(at + BEST_SIZE - 1 + n) = TEXT(at - 1 + n);
    for (n = 0; n != NAME_SIZE; ++n)
        TEXT(at + n) = '.';
    memcpy(&TEXT(at + 20), game.score, 3);

    view_do(V_CLEAR, 0);
    view_do(V_STAGE, 2);
    text_put(NEW_TITLE, T_CYAN);
    text_put(NEW_SCORE, T_WHITE);
    score_put(game.score, 21, 4, T_GOLD);
    name_put(at);
    for (;;) {
        for (n = 0; n != 32; ++n) {
            text_buf[0] = TEXT(LETTERS + n);
            text_buf[1] = 0;
            arg_a = n;
            arg_b = 16;
            view_do(V_TEXT, n == at_letter ? T_GOLD : T_DARK);
        }
        for (;;) {                  /* a key, and again while it is down */
            frames_wait(1);
            key = keys_read() & (C_FIRE | C_LEFT | C_RIGHT);
            if (!key) {
                was = 0;
                continue;
            }
            if (key != was) {
                was = key;
                wait = 23;
                break;
            }
            if (!--wait) {
                wait = 8;
                break;
            }
        }
        if (key & C_FIRE) {
            k = TEXT(LETTERS + at_letter);
            if (k == 'e')
                return;
            if (k == 'r') {
                if (size)
                    TEXT(at + --size) = '.';
            } else {
                TEXT(at + size) = k;
                if (++size == NAME_SIZE)
                    return;
            }
            name_put(at);
        } else if (key & C_RIGHT)
            at_letter = (at_letter + 1) & 31;
        else
            at_letter = (at_letter - 1) & 31;
    }
}

/* --- the start -------------------------------------------------------------*/

static uint8_t load(void)
{
    if (load_group(GROUP_PEOPLE) != SPO_OK || load_group(GROUP_TILES) != SPO_OK)
        return 0;
    /* The second palette of Layer 2 does not show, so the loading screen keeps its colours. */
    if (load_palette(SET_TILES, RPC_SELECT_LAYER_2_PALETTE_1) != SPO_OK
        || load_palette(SET_PEOPLE, RPC_SELECT_SPRITES_PALETTE_0) != SPO_OK)
        return 0;
    far_copy(DATA_GAME, DAT_FACTS, facts, FACTS_SIZE);
    far_copy(DATA_GAME, DAT_LOOKS, looks, 256);
    far_copy(DATA_GAME, DAT_TEXTS, texts, LEN_TEXTS);
    far_copy(DATA_GAME, DAT_STORY, story, LEN_STORY);
    return 1;
}

void *flow_run(void)
{
    if (!load())
        return 0;
    view_do(V_START, 0);
    machine_on();
    rules_do(R_INDEX);
    frames_wait(100);
    view_do(V_SETUP, 0);
    for (;;) {
        front_page();
        view_do(V_STAGE, 2);
        flight(M_FLIGHT);
        alone(M_DIGBY, 175);
        if (!play())
            ending();
        game_over();
        new_best();
    }
}
