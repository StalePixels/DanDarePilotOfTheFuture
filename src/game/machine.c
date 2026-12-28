#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>
#include <z80.h>

#include "irq/irq.h"
#include "mem/mem.h"
#include "rules/rules.h"
#include "game/machine.h"
#include "game/pages.h"

volatile uint8_t frames;
uint8_t frame_units;
uint8_t controls;
uint8_t arg_a, arg_b;
uint16_t arg_w;
uint8_t text_buf[40];
volatile uint16_t steps_done, frames_late;

/* --- the interrupts --------------------------------------------------------*/

static uint8_t vectors[63];         /* 32 of them, on a multiple of 32 */
void wait_isr(void);
extern uint8_t wait_room[767], wait_page;       /* sound.asm */
extern volatile uint8_t wait_in, wait_out, wait_busy;
void wait_start(void);

static void frame(void)
{
    ++frames;
}

void machine_on(void)
{
    uint8_t *v = (uint8_t *)(((uint16_t)vectors + 31) & 0xFFE0);

    wait_page = (uint8_t)(((uint16_t)wait_room + 255) >> 8);
    frame_units = 6;
    sp_irq_im2_on(v, frame);
    intrinsic_di();
    *(uint16_t *)(v + 6) = (uint16_t)wait_isr;  /* CTC channel 0 */
    if (sp_video_is_60hz())
        frame_units = 5;
    intrinsic_ei();
}

void frame_wait(void)
{
    uint8_t n = frames;

    while (n == frames)
        ;
}

/* --- the controls ----------------------------------------------------------*/

uint8_t key_row(uint8_t high)
{
    return ~z80_inp((uint16_t)high << 8 | 0xFE) & 0x1F;
}

uint8_t keys_read(void)
{
    uint8_t a, r = 0;

    switch (controls) {
    case 1:                         /* 5 6 7 8, and 0 */
        a = key_row(0xEF);
        if (a & 1) r = C_FIRE;
        if (a & 4) r |= C_RIGHT;
        if (a & 8) r |= C_UP;
        if (a & 16) r |= C_DOWN;
        if (key_row(0xF7) & 16) r |= C_LEFT;
        return r;
    case 2:
        a = z80_inp(0x1F);
        return a & 0x1F;
    case 3:                         /* 6 left, 7 right, 8 down, 9 up, 0 */
        a = key_row(0xEF);
        if (a & 1) r = C_FIRE;
        if (a & 2) r |= C_UP;
        if (a & 4) r |= C_DOWN;
        if (a & 8) r |= C_RIGHT;
        if (a & 16) r |= C_LEFT;
        return r;
    case 4:                         /* 1 left, 2 right, 3 down, 4 up, 5 */
        a = key_row(0xF7);
        if (a & 1) r = C_LEFT;
        if (a & 2) r |= C_RIGHT;
        if (a & 4) r |= C_DOWN;
        if (a & 8) r |= C_UP;
        if (a & 16) r |= C_FIRE;
        return r;
    }
    r = key_row(0xDF) & 3;          /* P right, O left */
    if (key_row(0xFD) & 1) r |= C_DOWN;
    if (key_row(0xFB) & 1) r |= C_UP;
    if (key_row(ROW_SPACE)) r |= C_FIRE;
    return r;
}

/* --- the speaker -----------------------------------------------------------*/

/* A sound of the original is five numbers: the length of a wait, how many tones, what each
 * tone adds to the wait, how many bits a tone has, and the bits. A wait is 45 T-states and
 * 13 for each count. The original stops for it. Here the CTC keeps the times, and the game goes on. */
#define SOUNDS 4
static uint16_t to_play[SOUNDS];
static uint8_t playing, s_wait, s_tones, s_add, s_bits, s_left, s_shape, s_level;
static uint16_t s_time;

static void wait_add(uint16_t t)
{
    uint8_t *p = (uint8_t *)((uint16_t)wait_page << 8 | wait_in);

    p[0] = (uint8_t)t;
    p[256] = (uint8_t)(t >> 8);
    ++wait_in;
}

void sound_add(uint16_t at)
{
    uint8_t n;

    for (n = 0; n != SOUNDS; ++n)
        if (!to_play[n]) {
            to_play[n] = at;
            return;
        }
}

static void sound_next(void)
{
    uint16_t at = to_play[0];
    uint8_t n;

    if (!at || wait_busy)
        return;
    for (n = 0; n != SOUNDS - 1; ++n)
        to_play[n] = to_play[n + 1];
    to_play[SOUNDS - 1] = 0;
    s_wait = FACT(at);
    s_tones = FACT(at + 1);
    s_add = FACT(at + 2);
    s_left = s_bits = FACT(at + 3);
    s_shape = FACT(at + 4);
    s_level = 0;
    s_time = 0;
    playing = 1;
}

void sound_step(void)
{
    uint8_t bit;

    if (!playing)
        sound_next();
    while (playing && (uint8_t)(wait_in - wait_out) < 240) {
        s_shape = s_shape << 1 | s_shape >> 7;
        bit = s_shape & 0x10;
        if (bit != s_level) {
            s_level = bit;
            wait_add(s_time ? s_time : 40);
            s_time = 0;
        }
        /* T-states of 3.5 MHz, two in a tick of the CTC */
        s_time += ((uint16_t)(s_wait ? s_wait : 256) * 13 + 45) >> 1;
        if (!--s_left) {
            s_left = s_bits;
            s_wait += s_add;
            s_time += 23;
            if (!--s_tones) {
                playing = 0;
                wait_add(s_time);
            }
        }
    }
    if (!wait_busy && wait_in != wait_out)
        wait_start();
}

void sound_off(void)
{
    memset(to_play, 0, sizeof to_play);
    playing = 0;
}

/* --- the banks -------------------------------------------------------------*/

void *rules_run(void *request);
void *view_run(void *request);

uint8_t rules_do(uint8_t what)
{
    uint8_t r;

    ZXN_WRITE_MMU2(PAGE_ORIG);
    ZXN_WRITE_MMU3(PAGE_ORIG + 1);
    r = (uint8_t)(uint16_t)sp_far16_ptr(rules_run, (void *)(uint16_t)what, SP_BANK16(BANK_RULES));
    return r;
}

uint8_t rules_scene(void)
{
    game.seed = game.seed * 41 + 1;
    return (uint8_t)(game.seed >> 8);
}

void view_do(uint8_t what, uint8_t n)
{
    sp_far16_ptr(view_run, (void *)((uint16_t)n << 8 | what), SP_BANK16(BANK_VIEW));
}

void far_copy(uint8_t page, uint16_t offset, uint8_t *to, uint16_t n)
{
    uint8_t old = ZXN_READ_MMU2(), old3 = ZXN_READ_MMU3();

    page += (uint8_t)(offset >> 13);
    ZXN_WRITE_MMU2(page);
    ZXN_WRITE_MMU3(page + 1);
    memcpy(to, (const uint8_t *)(0x4000 | (offset & 0x1FFF)), n);
    ZXN_WRITE_MMU2(old);
    ZXN_WRITE_MMU3(old3);
}
