/* Main memory: the interrupt, the keys, the speaker, and the ways into the banks. */
#ifndef MACHINE_H
#define MACHINE_H

#include <stdint.h>

/* --- time ------------------------------------------------------------------*/
#define UNITS 6                     /* 1/300 s in a frame of 50 Hz, and a step of the rules */
extern volatile uint8_t frames;     /* counts the frames of the screen */
extern uint8_t frame_units;         /* 6 at 50 Hz, 5 at 60 Hz */
void machine_on(void);              /* starts the interrupt */
void frame_wait(void);              /* to the start of the next one */

/* --- the controls ----------------------------------------------------------*/
extern uint8_t controls;            /* 0 keys, 1 cursor, 2 Kempston, 3 and 4 Interface 2 */
uint8_t keys_read(void);            /* C_ of rules.h */
uint8_t key_row(uint8_t high);      /* the five keys of a half row, a set bit is down */
#define ROW_CAPS  0xFE
#define ROW_1     0xF7
#define ROW_ENTER 0xBF
#define ROW_SPACE 0x7F

/* --- the speaker -----------------------------------------------------------*/
void sound_add(uint16_t at);        /* a sound of the original: its five numbers in FACT */
void sound_step(void);              /* once a frame */
void sound_off(void);

/* --- the banks -------------------------------------------------------------*/

/* Bank rules. */
enum { R_INDEX, R_GAME, R_ENTER, R_STEP, R_TICK, R_CLOCK, R_CAUGHT, R_ENDING, R_POPUP, R_OFF, R_STAGE };
extern uint8_t arg_a, arg_b;
extern uint16_t arg_w;
uint8_t rules_do(uint8_t what);

/* Bank view: view.h has the calls. */
void view_do(uint8_t what, uint8_t n);

/* Copies n bytes from a place of a page, for the banks. `to` is not in
 * 0x4000 to 0x7FFF. */
void far_copy(uint8_t page, uint16_t offset, uint8_t *to, uint16_t n);

uint8_t rules_scene(void);          /* a random number for a picture, from the rules' own */

/* For the tests: steps of the rules in play, and frames that came too late. */
extern volatile uint16_t steps_done, frames_late;

/* A text for the view. */
extern uint8_t text_buf[40];

#endif
