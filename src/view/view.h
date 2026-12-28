/* What the player sees. The view reads the state of the rules and never changes it. */
#ifndef VIEW_H
#define VIEW_H

#include <stdint.h>

/* The calls into bank view, with view_do(V_..., n). n is 0 where nothing is said. */
enum {
    V_START,        /* once: cuts the people for the sprites, and makes the walls */
    V_SETUP,        /* once: the hardware. Layer 2 is dark after it */
    V_ROOM,         /* draws the room in the hidden picture, with the panel, and shows it */
    V_STAGE,        /* a picture without the panel. n: 0 dark, 1 under the sky, 2 black, 3 with a frame */
    V_STEP,         /* after step n of the rules: takes the new places, and what changed */
    V_FRAME,        /* makes the sprites, n units of 1/300 s after the last frame */
    V_SEND,         /* right after the start of a frame: sends the sprites */
    V_CLEAR,        /* takes everybody away */
    V_SETTLE,       /* takes the places as they are, with no way from the last ones */
    V_TEXT,         /* text_buf at column arg_a, row arg_b in style n */
    V_POPUPS,       /* the messages as they are now. n 1: draws each again */
    V_WIPE,         /* takes the room away, n from 0 to 7 */
    V_CLEAN,        /* empties the page in the frame */
    V_LIGHT,        /* n: 1 the bright palette, 0 the usual one */
    V_ROWS,         /* a rainbow over the rows of text: n moves */
    V_SCROLL,       /* the line of text at the bottom goes 4 pixels: n is the next character, 0xFF: the same */
    V_SHIP,         /* the ship and the ground, n: 0 the first picture, 1 next frame */
    V_BLAST         /* the asteroid, n: 0 whole, 1 bursts, 2 the next frame of it */
};

/* Styles of text. */
enum { T_WHITE, T_GOLD, T_CYAN, T_PANEL, T_DARK };

#endif
