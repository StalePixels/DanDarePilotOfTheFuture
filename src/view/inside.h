/* What the files of bank view share. */
#ifndef INSIDE_H
#define INSIDE_H

#include <stdint.h>

/* Colours of set `tiles`: tools/art/palette.py. */
#define COL_BLACK  1
#define COL_STEEL  8
#define COL_SILVER 16
#define COL_ENAMEL 24
#define COL_ROSE   32
#define COL_BRASS  40
#define COL_GREEN  48
#define COL_DECK   56
#define COL_WALL   128u
#define COL_SKY    136u

extern uint8_t l2_front, l2_draw;       /* first page of the picture that shows, and of the one we draw in */
extern uint8_t outside;                 /* the room is under the sky */
extern uint8_t ago;                     /* 1/300 s of the last frame */

/* place.c */
void place_start(void);
void place_new(void);                   /* what moves in a new room */
void place_draw(void);                  /* the whole room */
void place_step(void);                  /* one step of what moves, and dirty places */
void cell(uint16_t at);
void backdrop(uint16_t at);
void font_tile(uint8_t t, uint8_t col, uint8_t row);
void font_over(uint8_t t, uint8_t col, uint8_t row);     /* its black shows what is behind */

/* text.c */
void letter(uint8_t c, uint8_t col, uint8_t row, const uint8_t *ink, uint8_t paper);
void popups_draw(void);
void popups_new(void);
void say(uint8_t col, uint8_t row, uint8_t style);
void rainbow(uint8_t n);
void story_step(uint8_t c);

/* panel.c */
void panel_draw(void);
void panel_step(void);

/* people.c */
void people_cut(void);
void people_start(void);
void people_step(uint8_t phase);
void people_settle(void);
void people_frame(void);
void people_send(void);
void people_clear(void);

/* scenes.c */
void ship(uint8_t n);
void blast(uint8_t n);

/* blit.asm: 8 x 8 pixels */
void blit_copy(const uint8_t *from, uint8_t *to) __preserves_regs(iyl,iyh) __z88dk_callee;
void blit_over(const uint8_t *from, uint8_t *to) __preserves_regs(iyl,iyh) __z88dk_callee;
void blit_letter(const uint8_t *bits, uint8_t *to, const uint8_t *ink, uint8_t paper) __preserves_regs(iyl,iyh) __z88dk_callee;

/* Layer 2: maps the 8K of row `row` of characters at 0x0000. */
#define L2_ROW(row) ZXN_WRITE_MMU0(l2_draw + ((uint8_t)(row) >> 2))
#define L2_AT(row, col) ((uint8_t *)((uint16_t)((uint8_t)(row) & 3) << 11 | (uint8_t)((col) << 3)))

/* A place in a page mapped at 0x2000 to read from. */
#define FROM(off) ((uint8_t *)(0x2000u | (uint16_t)(off)))

uint8_t rules_scene(void);              /* main memory: a random number for a picture */
void rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour);

#endif
