/* Everybody on hardware sprites, and the shots and mines.
 *
 * The rules move somebody by whole columns, and the pictures of a walk have the body at other
 * places in their columns. Between two passes a body goes from where it was to where it is,
 * a part in each frame. The place of a body is that of its head. */
#include <string.h>
#include <arch/zxn.h>
#include <z80.h>

#include "rules/rules.h"
#include "spooge.h"
#include "game/machine.h"
#include "game/pages.h"
#include "view/view.h"
#include "view/inside.h"

#define PASS    18                  /* 1/300 s in a pass of the rules */
#define LOOKS   0x35
#define TILES   6                   /* patterns of a picture: 2 beside each other, 3 rows */
#define P_BEAM  36                  /* and 37 */
#define P_MINE  38                  /* and 39 */
#define NOBODY  0xFF

static const uint8_t ids_body[LOOKS] = {
#define P(n) PIC_PEOPLE_P##n
#define N 0xFF
    P(00), P(01), P(02), P(03), P(04), P(05), P(06), P(07), P(08), P(09), P(0A), P(0B), P(0C), P(0D), P(0E), P(0F),
    N, N, N, N, P(14), P(15), P(16), P(17), P(18), P(19), P(1A), P(1B), P(1C), P(1D), P(1E), P(1F),
    P(20), P(21), P(22), P(23), P(24), P(25), P(26), P(27), P(28), P(29), P(2A), N, N, P(2D), P(2E), P(2F),
    N, P(31), P(32), P(33), P(34)
};

typedef struct {
    int16_t x0, x1;                 /* the head: where it was, and where it goes */
    uint8_t y0, y1;
    uint8_t age;                    /* 1/300 s since the last pass */
    uint8_t look, left, there;
    uint8_t loaded;                 /* the picture in its patterns */
    uint8_t half;                   /* which of its two sets of patterns shows */
} spot_t;

static spot_t spots_body[3];
/* WORKAROUND(z88dk #3217): z80asm warns "integer range" for an index into an array of a 16K
 * bank, so each has a pointer to it. The plain form has none. */
static spot_t *const spots = spots_body;
static const uint8_t *people_ids = ids_body;
static uint8_t head_body[LOOKS];
static uint8_t *const head = head_body;         /* the middle of the head in a picture */
static uint8_t even_body[LOOKS];
static uint8_t *const even = even_body;         /* the same, moved so that a walk is even */

static uint8_t sprites_body[128 * 5];
static uint8_t *const sprites = sprites_body;
static uint8_t *put;
static uint8_t n_put, n_last, n_send;
typedef struct { uint8_t look, slot; } send_t;
static send_t send_body[3];
static send_t *const sends = send_body;
static uint8_t mine_age;

static void nobody(void)
{
    spot_t *s = spots;
    uint8_t n;

    for (n = 3; n; --n, ++s)
        s->there = 0;
}

/* --- the start -------------------------------------------------------------*/

/* Cuts a picture into 16 x 16 patterns. The page of the picture is at 0x4000, the one for the
 * patterns at 0x6000. */
static void cut(uint8_t n)
{
    pic_t pic;
    uint8_t x, y, w, first = 0xFF, last = 0, lines = 0, lit;
    const uint8_t *from;
    uint8_t *to = (uint8_t *)(0x6000 + (uint16_t)(n % IN_PAGE) * LOOK_BYTES);

    ZXN_WRITE_MMU3(PAGE_PEOPLE + n / IN_PAGE);
    memset(to, 0xE3, LOOK_BYTES);
    pic_get(people_ids[n], &pic);
    ZXN_WRITE_MMU2(pic.page);
    from = (const uint8_t *)(0x4000 + pic.off);
    w = (uint8_t)pic.w;
    for (y = 0; y != (uint8_t)pic.h; ++y) {
        lit = 0;
        for (x = 0; x != w; ++x, ++from) {
            to[((uint16_t)((y >> 4) << 1 | x >> 4) << 8) + ((y & 15) << 4 | (x & 15))] = *from;
            if (*from != 0xE3 && lines < 4) {
                lit = 1;
                if (x < first)
                    first = x;
                if (x > last)
                    last = x;
            }
        }
        lines += lit;
    }
    head[n] = (first + last) >> 1;
}

/* The pictures of a walk go on by 3 to 8 pixels. 24 pixels in five of them are 4.8 each, so
 * a picture is drawn up to 2 pixels from its place. */
static void even_walk(uint16_t row, int8_t way)
{
    int16_t place[5], sum = 0, x = 0;
    uint8_t look[5], n, v, step = 0;

    for (n = 0; n != 5; ++n) {
        while ((v = FACT(row + (++step & 7))) >= 0x40)
            x += way;
        look[n] = v;
        place[n] = x + head[v];
        sum += place[n];
    }
    if (way > 0)
        sum -= 48;
    else
        sum += 48;
    for (n = 0; n != 5; ++n) {
        x = (sum + 2 + 100) / 5 - 20;       /* never less than 0 before the division */
        even[look[n]] = head[look[n]] + (int8_t)(x - place[n]);
        sum += 3 * way;
    }
}

void people_cut(void)
{
    uint8_t n;

    for (n = 0; n != LOOKS; ++n)
        if (people_ids[n] != 0xFF) {
            cut(n);
            even[n] = head[n];
        }
    even_walk(0xC1CF, 8);
    even_walk(0xC1D7, 8);
    even_walk(0xC1DF, -8);
}

static uint8_t own_body[256];
static uint8_t *const own = own_body;

/* Sends 256 bytes and more to the pattern RAM. */
static const uint8_t *send_from;
static uint16_t send_bytes;

static void send_patterns(void) __naked __preserves_regs(d,e,iyl,iyh)
{
/* for (n = 0; n != send_bytes; ++n)
 *     z80_outp(0x5B, send_from[n]); */
__asm
    ld hl,(_send_from)
    ld (send_a),hl
    ld hl,(_send_bytes)
    ld (send_len),hl
    ld hl,send_list
    ld bc,0x106B
    otir
    ret
send_list:
    defb 0x83                       ; stop
    defb 0x7D                       ; A to B, with address and length
send_a:
    defw 0
send_len:
    defw 0
    defb 0x54, 0x02                 ; A: memory, up, 2 cycles
    defb 0x68, 0x02                 ; B: port, fixed, 2 cycles
    defb 0xAD                       ; all at once, to
    defw 0x005B
    defb 0x82                       ; stop at the end
    defb 0xCF                       ; load
    defb 0x87                       ; go
__endasm;
}

static void own_send(uint8_t pattern)
{
    z80_outp(0x303B, pattern);
    send_from = own;
    send_bytes = 256;
    send_patterns();
}

/* Colours of set `people`: tools/art/palette.py. */
#define COL_BEAM  96
#define COL_FIRE  104

void people_start(void)
{
    static const uint8_t ball_body[8] = { 0x3C, 0x7E, 0xFF, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C };
    static const uint8_t *ball = ball_body;
    uint8_t k, x, y, d;

    ZXN_NEXTREG(0x15, 0x41);        /* sprites on, over Layer 2 but for its priority colours; the lowest number on top */
    ZXN_NEXTREG(0x4B, 0xE3);
    ZXN_NEXTREG(0x1C, 0x02);
    ZXN_WRITE_REG(0x19, 8);
    ZXN_WRITE_REG(0x19, 247);
    ZXN_WRITE_REG(0x19, 8);
    ZXN_WRITE_REG(0x19, 151);
    for (k = 0; k != 2; ++k) {      /* a shot is a line of 8, bright inside */
        memset(own, 0xE3, 256);
        for (x = 0; x != 8; ++x) {
            own[x] = COL_BEAM + k;
            own[16 + x] = COL_BEAM + 3;
            own[32 + x] = COL_BEAM + k;
        }
        own_send(P_BEAM + k);
    }
    for (k = 0; k != 2; ++k) {      /* a mine burns */
        memset(own, 0xE3, 256);
        for (y = 0; y != 8; ++y)
            for (x = 0; x != 8; ++x)
                if (ball[y] << x & 0x80) {
                    d = (x < 4 ? 3 - x : x - 4) + (y < 4 ? 3 - y : y - 4);
                    d = d < 5 ? d + k : 5;
                    own[y << 4 | x] = COL_FIRE + (d > 4 ? 0 : 4 - d);
                }
        own_send(P_MINE + k);
    }
    for (k = 0; k != 3; ++k)
        spots[k].loaded = NOBODY;
    n_last = 128;
    people_clear();
}

/* --- where they are --------------------------------------------------------*/

static void body_step(spot_t *s, const body_t *b)
{
    int16_t x;
    uint8_t m, was = s->there;

    s->there = b->state && b->look < LOOKS && people_ids[b->look] != 0xFF && !(FACT(0xC251 + b->state) & CAN_DRAW);
    if (!s->there)
        return;
    s->look = b->look;
    s->left = b == &dan && b->left;
    m = even[b->look];
    if (s->left)
        m = (WIDTH(b->look) << 3) - 1 - m;
    x = (int16_t)((int8_t)b->x) * 8 + m;
    s->x0 = s->x1;
    s->y0 = s->y1;
    s->x1 = x;
    s->y1 = b->y;
    x -= s->x0;
    if (!was || x > 24 || x < -24 || (uint8_t)(s->y1 - s->y0 + 24) > 48) {
        s->x0 = s->x1;
        s->y0 = s->y1;
    }
    s->age = 0;
}

void people_step(uint8_t phase)
{
    if (phase == 1) {
        body_step(&spots[0], &dan);
        body_step(&spots[2], &second);
        mine_age = 0;
    } else if (phase == 3)
        body_step(&spots[1], &treen);
}

void people_settle(void)
{
    nobody();
    people_step(1);
    people_step(3);
}

/* --- the pictures ----------------------------------------------------------*/

static void sprite(int16_t x, uint8_t y, uint8_t pattern, uint8_t flags)
{
    if (x < 1 || x > 319 || n_put == 128)
        return;
    *put++ = (uint8_t)x;
    *put++ = y;
    *put++ = flags | (x > 255);
    *put++ = 0xC0 | pattern;
    *put++ = 0;
    ++n_put;
}

/* d * (PASS - age) / PASS, for small d. */
static int16_t part(int16_t d, uint8_t age)
{
    return age >= PASS ? 0 : (int16_t)(d * (int16_t)(PASS - age) * 7) >> 7;
}

static void body(uint8_t k)
{
    spot_t *s = &spots[k];
    send_t *w;
    int16_t x;
    uint8_t y, m, rows, r, base;

    if (!s->there)
        return;
    if (s->loaded != s->look) {
        s->loaded = s->look;
        s->half ^= 1;
        w = sends + n_send;
        w->look = s->look;
        w->slot = (k * 2 + s->half) * TILES;
        ++n_send;
    }
    s->age += ago;
    if (s->age > PASS)
        s->age = PASS;
    base = (k * 2 + s->half) * TILES;
    x = s->x1 - part(s->x1 - s->x0, s->age) + 32;
    y = s->y1 - (uint8_t)part((int16_t)s->y1 - s->y0, s->age) + 33 - HEIGHT(s->look);
    m = head[s->look];
    rows = (HEIGHT(s->look) + 15) >> 4;
    if (s->left) {
        x -= (WIDTH(s->look) << 3) - 1 - m;
        if (WIDTH(s->look) == 3)
            x -= 8;
    } else
        x -= m;
    for (r = 0; r != rows; ++r, y += 16, base += 2)
        if (s->left) {
            sprite(x, y, base + 1, 0x08);
            sprite(x + 16, y, base, 0x08);
        } else {
            sprite(x, y, base, 0);
            sprite(x + 16, y, base + 1, 0);
        }
}

static void shots_put(void)
{
    shot_t *s = shots;
    uint8_t n, c, k;
    const uint8_t *p;

    for (n = SHOTS; n; --n, ++s) {
        if (!s->way)
            continue;
        for (p = &s->x, k = 3; k; --k, ++p) {
            c = *p;
            if (!(c & 0xC0))
                sprite((int16_t)((c & 31) << 3) + 32, s->y + 31, P_BEAM + (s->colour == 7), 0);
        }
    }
}

static void mines_put(void)
{
    mine_t *m = mines;
    uint8_t n, t;
    int16_t dx, dy;

    mine_age += ago;
    if (mine_age > PASS)
        mine_age = PASS;
    for (n = MINES; n; --n, ++m) {
        if (!(m->kind & 0x80))
            continue;
        t = 2 * m->way;
        dy = part((int16_t)(int8_t)FACT(0xC28D + t), mine_age);
        dx = part((int16_t)(int8_t)FACT(0xC28E + t) * 8, mine_age);
        sprite((int16_t)m->x * 8 - dx + 32, m->y - (uint8_t)dy + 32, P_MINE + (game.frame >> 1 & 1), 0);
    }
}

void people_frame(void)
{
    put = sprites;
    n_put = 0;
    shots_put();
    mines_put();
    body(0);
    body(1);
    body(2);
    while (n_put < n_last) {        /* those of the last picture go. They keep five bytes */
        *put++ = 0;
        *put++ = 0;
        *put++ = 0;
        *put++ = 0x40;
        *put++ = 0;
        ++n_put;
    }
}

void people_clear(void)
{
    put = sprites;
    n_put = 0;
    n_send = 0;
    nobody();
    n_last = 128;
    while (n_put != 128) {
        *put++ = 0;
        *put++ = 0;
        *put++ = 0;
        *put++ = 0x40;
        *put++ = 0;
        ++n_put;
    }
    people_send();
}

static void send_sprites(void) __naked __preserves_regs(iyl,iyh)
{
/* z80_outp(0x303B, 0);
 * for (n = n_put * 5; n; --n)
 *     z80_outp(0x57, *p++); */
__asm
    ld bc,0x303B
    xor a
    out (c),a
    ld a,(_n_put)
    or a
    ret z
    ld hl,_sprites_body
    ld c,0x57
send_sprites_1:
    outinb
    outinb
    outinb
    outinb
    outinb
    dec a
    jr nz,send_sprites_1
    ret
__endasm;
}

void people_send(void)
{
    uint8_t n, old = ZXN_READ_MMU3(), look;
    send_t *w = sends;

    for (n = n_send; n; --n, ++w) {
        look = w->look;
        ZXN_WRITE_MMU3(PAGE_PEOPLE + look / IN_PAGE);
        z80_outp(0x303B, w->slot);
        send_from = (const uint8_t *)(0x6000 + (uint16_t)(look % IN_PAGE) * LOOK_BYTES);
        send_bytes = LOOK_BYTES;
        send_patterns();
    }
    n_send = 0;
    ZXN_WRITE_MMU3(old);
    send_sprites();
    while (n_put && !(sprites[n_put * 5 - 2] & 0x80))
        --n_put;
    n_last = n_put;
}
