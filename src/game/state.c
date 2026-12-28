/* The state of the game, in main memory: the rules change it, the view reads it. */
#include "rules/rules.h"

body_t dan, treen, second, left_treen, left_second;
shot_t shots[SHOTS];
mine_t mines[MINES];
thing_t things[THINGS];
uint8_t tiles[768], flags[768];
popup_t popups[POPUPS];
game_t game;
dirty_t dirty[DIRTY];
uint8_t dirty_n;
uint16_t noises[NOISES];
uint8_t noise_n, flashes;
uint8_t facts[FACTS_SIZE], looks[256];
uint16_t object_at[256], room_at[256];

uint8_t game_phase;
