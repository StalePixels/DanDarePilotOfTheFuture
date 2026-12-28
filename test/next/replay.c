/* Runs src/rules on this computer with the keys of a run on the Next (play.lua), and compares the
 * whole state after each step.     replay TAPE STEPS */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../src/rules/rules.h"

uint8_t orig_rooms[65536];
static uint8_t clean[65536];
static uint16_t mix;
#define SIZE 235

uint8_t rules_random(void)
{
    mix ^= mix << 7; mix ^= mix >> 9; mix ^= mix << 8;
    return (uint8_t)(mix >> 5) & 127;
}

static uint8_t step(uint8_t keys)
{
    game.keys = keys;
    mix += keys;
    if (!mix) mix = 1;
    noise_n = flashes = dirty_n = 0;
    return rules_step();
}

/* What is in a free slot of a message or a mine does not count. */
static void tidy(uint8_t *b)
{
    int i;
    for (i = 0; i < 2; ++i) if (!b[140 + 7 * i]) memset(b + 140 + 7 * i, 0, 7);
    for (i = 0; i < 3; ++i) if (!b[128 + 4 * i]) memset(b + 128 + 4 * i, 0, 4);
    for (i = 0; i < 10; ++i) if (!b[48 + 8 * i]) memset(b + 48 + 8 * i, 0, 8);
}

static void state(uint8_t *b)
{
    memcpy(b, &dan, 16); memcpy(b + 16, &treen, 16); memcpy(b + 32, &second, 16); memcpy(b + 48, shots, 80);
    memcpy(b + 128, mines, 12); memcpy(b + 140, popups, 14); memcpy(b + 154, &game, 81);
    tidy(b);
}

static void start(uint16_t seed, uint8_t frame, uint8_t passes)
{
    memcpy(orig_rooms, clean, 65536);
    mix = 0x2D35;
    game.seed = seed; game.frame = frame; game.passes = passes;
    rules_game();
    rules_enter();
}

int main(int argc, char **argv)
{
    FILE *in = fopen(argv[1], "rb"), *p = fopen(argv[2], "rb");
    static uint8_t want[SIZE], have[SIZE];
    long n = 0, rooms = 0, jails = 0;
    int i, bad = 0;
    game_t *g = (game_t *)(want + 154);
    uint32_t seed;
    uint8_t e;
    if (sizeof(body_t) != 16 || sizeof(shot_t) != 8 || sizeof(game_t) != 81 || sizeof(popup_t) != 7) { printf("sizes %zu %zu\n", sizeof(game_t), sizeof(popup_t)); return 2; }
    if (!in || fseek(in, 7177, SEEK_SET) || fread(clean + 0x6400, 1, 39936, in) != 39936 || !p) return 2;
    memcpy(orig_rooms, clean, 65536);
    memcpy(facts, clean + FACTS_FIRST, FACTS_SIZE);
    memcpy(looks, clean + 0xCF00, 256);
    rules_index();
    if (fread(want, 1, SIZE, p) != SIZE) return 2;
    tidy(want);
    for (seed = 0; seed < 65536; ++seed) {      /* the seed of the game: the first step tells it */
        start(seed, g->frame, g->passes - 1);
        step(g->keys);
        state(have);
        if (!memcmp(have, want, SIZE)) break;
    }
    if (seed == 65536) { puts("no seed gives the first step"); return 1; }
    start(seed, g->frame, g->passes - 1);
    do {
        tidy(want);
        e = step(g->keys);
        state(have);
        for (i = 0; i < SIZE; ++i)
            if (have[i] != want[i]) { printf("step %ld room %02x: byte %d is %02x on the Next, not %02x\n", n, game.room, i, want[i], have[i]); if (++bad > 8) return 1; }
        if (bad) return 1;
        ++n;
        if (e == EV_CAUGHT) {
            for (i = 0; i < 24; ++i) rules_tick();
            rules_popup(0, 12, 0, 0xF8);
            for (i = 0; i < 0x7530; ++i) rules_clock();
            e = rules_caught() == EV_OVER ? EV_OVER : EV_ROOM;
            ++jails;
        }
        if (e == EV_ROOM) { e = rules_enter(); ++rooms; }
        else if (!e) rules_tick();
        if (e == EV_OVER) break;
    } while (fread(want, 1, SIZE, p) == SIZE);
    printf("%ld steps equal, %ld rooms, %ld times caught%s\n", n, rooms, jails, e == EV_OVER ? ", then the game is over" : "");
    return 0;
}
