/* The rules of the game: what Dan, the Treens and the asteroid do. They read the original's
 * tables and rooms, change the state below, and never touch the screen or the speaker.
 *
 * A pass of the original is three frames. rules_step does one frame of it. */
#ifndef RULES_H
#define RULES_H

#include <stdint.h>

#ifdef HOST
#pragma pack(1)
#endif

/* --- the original's data ---------------------------------------------------*/

/* Its tables and messages, a copy in main memory. An address is the original's. */
#define FACTS_FIRST 0xC133u
#define FACTS_SIZE  0x730u
extern uint8_t facts[FACTS_SIZE];
#define FACT(a) facts[(uint16_t)(a) - FACTS_FIRST]

/* Four bytes for each picture of somebody: offset (2), width in characters, height. */
extern uint8_t looks[256];
#define WIDTH(n)  looks[(uint8_t)((n) * 4 + 2)]
#define HEIGHT(n) looks[(uint8_t)((n) * 4 + 3)]

/* Its objects and rooms, 0x6400 to 0xA3FF. The rules change the rooms: what is shot stays shot. */
#ifdef HOST
extern uint8_t orig_rooms[65536];
#define ORIG(a) orig_rooms[(uint16_t)(a)]
#else
#define ORIG(a) (*(volatile uint8_t *)((uint16_t)(a) - 0x2400u))   /* two pages at 0x4000 */
#endif
extern uint16_t object_at[256], room_at[256];

/* --- the controls ----------------------------------------------------------*/

#define C_RIGHT 1
#define C_LEFT  2
#define C_DOWN  4
#define C_UP    8
#define C_FIRE  16

/* --- the state -------------------------------------------------------------*/

/* What somebody does. */
enum { S_NONE, S_WALK, S_JUMP = 4, S_LIFT, S_CROUCH, S_FALL, S_LAND, S_HIT, S_TURN, S_TURN2, S_TURN3,
       S_AIM, S_FIRE, S_LOWER, S_KNEEL, S_KNEEL2, S_KNEEL_FIRE, S_FOLLOW };

typedef struct {
    uint8_t state;
    uint8_t left;           /* 0x40: looks to the left */
    uint8_t y, x;           /* the lowest line, and the column of 8 pixels */
    uint8_t look;           /* the number of the picture */
    uint16_t walk;          /* its row of 8 steps, in FACT */
    uint16_t fall;          /* where the hit is played, in FACT */
    uint8_t step;           /* 0 to 7 in the row, and on */
    uint8_t jump;           /* counts in a jump, a fall and the other states */
    uint8_t want;           /* the controls */
    uint8_t bend;           /* counts in a crouch. A robot: how long it is stunned */
    uint8_t leaves;         /* 4 and more: left, right, up, down; 8: is gone */
    uint8_t was;            /* the state before a hit */
    uint8_t can;            /* what the state allows not: CAN_ */
} body_t;

#define CAN_DRAW   0x01     /* set: is not there */
#define CAN_STEER  0x04     /* set: only fire is read */
#define CAN_HURT   0x08
#define CAN_WALK   0x20
#define CAN_FIRE   0x40
#define CAN_STAND  0x80

extern body_t dan, treen, second;       /* second: a Treen, a robot or the Mekon */
extern body_t left_treen, left_second;  /* those of the room before this one */

#define SHOTS 10
typedef struct {
    uint8_t way;            /* 0: free, 1: right, 0x81: left */
    uint8_t x;              /* column. 0x40: new, 0x20: hits, 0x80: over */
    uint8_t x1, x2, x3;     /* where it was */
    uint8_t colour;
    uint8_t y;
    uint8_t range;
} shot_t;
extern shot_t shots[SHOTS];

#define MINES 3
typedef struct {
    uint8_t kind;           /* 0: free. bit 7: is seen */
    uint8_t y, x, way;      /* way: 0 is up, then clockwise in eighths */
} mine_t;
extern mine_t mines[MINES];

#define THINGS 9
typedef struct {
    uint8_t y, x;           /* x has the kind in the high three bits. Both 0xFF: the end */
    uint16_t at;            /* its three bytes in the room */
} thing_t;
extern thing_t things[THINGS];
enum { T_GUN, T_GUN2, T_GUN3, T_FLOOR_GUN, T_ENERGY, T_AMMO, T_PART };

/* The room, 32 columns and 24 rows. */
#define SOLID  0x40
#define SET_B  0x10
#define FONT   0x20         /* a tile of the font */
#define FRONT  0x80         /* hides people. Only tiles 0 to 7 do not */
extern uint8_t tiles[768], flags[768];

#define POPUPS 2
typedef struct {
    uint8_t phase;          /* 0: none, 1: new, 2: shows, 3: goes */
    uint8_t time;           /* passes */
    uint16_t at;            /* row * 32 + column */
    uint16_t text;          /* FACT: columns, rows, characters */
    uint8_t look;           /* colours, and bit 7: draw it now */
} popup_t;
extern popup_t popups[POPUPS];

typedef struct {
    uint8_t room, next, before, before2;
    uint8_t level;          /* '1' to '5' */
    uint8_t over;           /* not 0: the clock is at its end */
    uint8_t carries;        /* 0xFF: Dan has a part of the key */
    uint8_t parts;          /* parts in their places */
    uint8_t caught;         /* bit 7: Dan is caught, with the message */
    uint8_t energy;         /* 0 to 103 */
    uint8_t change;         /* that much energy goes; bit 7: it comes back */
    uint8_t ammo, blink;
    uint8_t gun;            /* counts between two shots */
    uint8_t idle;           /* passes without a key, to 99 */
    uint8_t lift;           /* 1: a lift moves */
    uint8_t told;           /* tip n is told: 0x80 >> n */
    uint8_t score[4];       /* two digits in each, the last is 0 */
    uint8_t hours, minutes, seconds, parts50;
    uint8_t face, face_time, face_text;     /* the talker on the panel */
    uint8_t passes;
    uint8_t frame;          /* counts frames of 1/50 s */
    uint8_t keys;
    uint8_t queue[8];       /* messages to come, 0xFF: none */
    uint8_t living[32];     /* a bit for each room, the high one first: its Treen lives */
    uint8_t doors[8];       /* where Treens come in: y, x; two on each side */
    uint16_t seed;
} game_t;
extern game_t game;

/* --- what the view and the sound have to do --------------------------------*/

/* Places of the room that changed. */
#define DIRTY 8
typedef struct { uint16_t at; uint8_t rows, cols; } dirty_t;
extern dirty_t dirty[DIRTY];
extern uint8_t dirty_n;

/* Sounds of this frame, as addresses of FACT. */
#define NOISES 6
extern uint16_t noises[NOISES];
extern uint8_t noise_n;
extern uint8_t flashes;     /* how often the picture turns over */
extern uint8_t game_phase;  /* the step that comes: 0 or 1 moves Dan and the second one, 3 the Treen */

/* --- the calls -------------------------------------------------------------*/

enum { EV_NONE, EV_ROOM, EV_CAUGHT, EV_OVER };

void rules_index(void);     /* once: finds the objects and rooms */
void rules_game(void);      /* a new game */
uint8_t rules_enter(void);  /* goes to game.next. EV_NONE, or EV_OVER for the way out */
uint8_t rules_step(void);   /* one frame. After EV_ROOM: rules_enter */
void rules_tick(void);      /* 50 times a second, after each step and in each wait */
void rules_clock(void);     /* the part of it that is the clock. EV_CAUGHT costs 30000 of these: 10 minutes */
uint8_t rules_caught(void); /* then Dan goes to the cell. EV_NONE: then rules_enter */
uint8_t rules_ending(void); /* 0x19: time is over, 0x1A: Dan is lost, 0x1B: Dan is home */
void rules_say(uint8_t message);
void rules_popups(void);
void rules_popup(uint8_t slot, uint8_t message, uint16_t at, uint8_t look);
void rules_popups_off(void);
void rules_score(uint16_t bcd);
void rules_object(uint8_t object, uint16_t at);     /* puts an object in the room */
uint8_t rules_rnd(void);

uint8_t rules_random(void);     /* 0 to 127, not from here: the refresh register of the original */

#endif
