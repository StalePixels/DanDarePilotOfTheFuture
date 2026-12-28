/* Runs the original's code and src/rules side by side, with the same keys and the same
 * random numbers, and compares the whole state after each frame.
 *
 *   compare TAPE SEED PASSES MODE
 *
 * MODE 0: keys at random. 1: Dan starts in a room at random, again and again. 2: as 1, and
 * parts of the key come and go. 3: Dan brings parts to the room of the key, and often nobody
 * touches a key. The interrupt runs at each HALT, and not at other times. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "z80.h"
#include "../../src/rules/rules.h"

uint8_t orig_rooms[65536];
static u8 queue[4096];
static int put, got, bad_random, trace;
static uint32_t seed;
static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
static u8 read_r(void) { u8 v = rnd() >> 9 & 127; queue[put++ & 4095] = v; return v; }
uint8_t rules_random(void) { if (got >= put) { bad_random = 1; return 0; } return queue[got++ & 4095]; }
static u8 keys;
static u8 port_in(u16 p)
{
    u8 h = p >> 8, v = 0xFF;
    if (h == 0x7F && keys & 16) v &= ~1;
    if (h == 0xFB && keys & 8) v &= ~1;
    if (h == 0xFD && keys & 4) v &= ~1;
    if (h == 0xDF) v &= ~(keys & 3);
    return v;
}

static long pass;
static int bad;
static void same(const char *name, int ours, int theirs)
{
    if (ours != theirs) { printf("pass %ld room %02x: %s is %x, the original has %x\n", pass, game.room, name, ours, theirs); bad = 1; }
}

static void body(const char *who, body_t *b, u16 at)
{
    char t[40];
    const u8 *o = M + at;
#define F(f, v) sprintf(t, "%s." #f, who); same(t, b->f, v)
    F(state, o[0] & 31);
    if (!b->state && !(o[0] & 31) && b != &dan) return;
    F(left, o[0] & 64); F(y, o[1]); F(x, o[2]); F(look, o[3]); F(walk, rd16(at + 4)); F(step, o[8]); F(jump, o[9]);
    F(want, o[10]); F(bend, o[11]); F(was, o[13] & 31); F(leaves, o[12]);
    if (b->state == S_HIT) F(fall, rd16(at + 6));
}

/* The original draws somebody whose head is over the top of the screen into its own map. */
static int broken(void)
{
    static const u16 who[] = { 0xC061, 0xC08B, 0xC0B5 };
    int i;
    for (i = 0; i < 3; ++i) if (M[who[i]] & 31 && M[who[i] + 1] + 1 < HEIGHT(M[who[i] + 3])) return 1;
    return 0;
}

static void compare(void)
{
    int i, k;
    body("dan", &dan, 0xC061); body("treen", &treen, 0xC08B); body("second", &second, 0xC0B5);
    body("left_treen", &left_treen, 0xC0DF); body("left_second", &left_second, 0xC109);
    for (i = 0; i < SHOTS; ++i) {
        u8 *o = M + 0x6200 + 10 * i;
        same("shot.way", shots[i].way, o[0]);
        if (!o[0]) continue;
        same("shot.x", shots[i].x, o[3]); same("shot.x1", shots[i].x1, o[4]); same("shot.x2", shots[i].x2, o[5]);
        same("shot.x3", shots[i].x3, o[6]); same("shot.y", shots[i].y, o[8]); same("shot.range", shots[i].range, o[9]);
        same("shot.colour", shots[i].colour, o[7]);
    }
    for (i = 0; i < MINES; ++i) {
        u8 *o = M + 0x6299 + 4 * i;
        same("mine.kind", mines[i].kind & 0x7F, o[0] & 0x7F);
        if (!o[0]) continue;
        same("mine.y", mines[i].y, o[1]); same("mine.x", mines[i].x, o[2]); same("mine.way", mines[i].way, o[3]);
    }
    for (i = 0; i < 8; ++i) {
        u8 *o = M + 0x62A5 + 4 * i;
        same("thing.y", things[i].y, o[0]); same("thing.x", things[i].x, o[1]);
        if (o[0] == 0xFF) break;
        same("thing.at", things[i].at, rd16(0x62A5 + 4 * i + 2));
    }
    for (i = 0; i < 640; ++i) {
        if (tiles[i] != M[0x5F00 + i]) { same("tile", i << 8 | tiles[i], i << 8 | M[0x5F00 + i]); break; }
        if ((flags[i] ^ M[0x5C00 + i]) & (SOLID | SET_B)) { same("flags", i << 8 | flags[i], i << 8 | M[0x5C00 + i]); break; }
    }
    for (i = 0; i < POPUPS; ++i) {
        u8 *o = M + 0xC3B8 + 8 * i;
        same("popup.phase", popups[i].phase, o[0]);
        if (!o[0]) continue;
        same("popup.time", popups[i].time, o[1]); same("popup.at", popups[i].at, rd16(0xC3B8 + 8 * i + 2));
        same("popup.text", popups[i].text, rd16(0xC3B8 + 8 * i + 4)); same("popup.look", popups[i].look, o[6]);
    }
#define G(f, a) same(#f, game.f, M[a])
    G(room, 0x6266); G(before, 0x6265); G(level, 0xC429); G(over, 0x6267); G(carries, 0x6268); G(parts, 0x6269); G(caught, 0x626A);
    for (k = 0; k < 8 && !(0x80 >> k & M[0x6272]); ++k) ;
    same("energy", game.energy, M[0x626B] * 8 + k);
    G(change, 0x6271); same("ammo", game.ammo, M[0x6295] & 127); G(gun, 0x6298); G(idle, 0x6264); G(lift, 0x626C); G(told, 0x626D);
    G(score[0], 0x626E); G(score[1], 0x626F); G(score[2], 0x6270);
    G(hours, 0x62DA); G(minutes, 0x62DB); G(seconds, 0x62DC); G(parts50, 0x62DD);
    G(face, 0x62DF); G(face_text, 0x62E1); if (game.face) G(face_time, 0x62E0);
    G(frame, 0x62D8); G(passes, 0x62D9);
    for (i = 0; i < 8; ++i) { same("queue", game.queue[i], M[0xC80D + i]); if (game.queue[i] == 0xFF) break; }
    for (i = 0; i < 32; ++i) same("living", game.living[i], M[0x6273 + i]);
    for (i = 0; i < 8; i += 2) { same("door.y", game.doors[i], M[0x62E4 + i]); if (game.doors[i] != 0xFF) same("door.x", game.doors[i + 1], M[0x62E5 + i]); }
    same("seed", game.seed, rd16(0xC16D));
    for (i = 0x7DC9; i < 0x9596; ++i) if (orig_rooms[i] != M[i]) { same("rooms", i << 8 | orig_rooms[i], i << 8 | M[i]); break; }
    if (bad_random || got != put) { printf("pass %ld room %02x: random numbers %d, not %d\n", pass, game.room, got, put); bad = 1; }
    put = got = bad_random = 0;
}

/* Runs the interrupt from start to end, at a HALT. */
static void interrupt(void)
{
    u16 back = Z.pc;
    push(back);
    Z.pc = 0xB62B;
    while (Z.pc != back) {
        if (Z.pc == 0xB68F) { Z.pc = pop(); continue; }     /* the pause key */
        step1();
    }
}

static void skip_call(void) { Z.pc = pop(); }

int main(int argc, char **argv)
{
    static u8 seen[256];
    long passes = atol(argv[3]);
    int mode = atoi(argv[4]), hold = 0, i, e = 0, rooms = 0, events[8] = { 0 }, in_game = 0;
    FILE *in = fopen(argv[1], "rb");
    static const u8 pick[16] = { 1, 1, 1, 2, 2, 2, 8, 9, 10, 4, 16, 17, 18, 0, 8, 4 };
    trace = argc > 5;
    if (!in || fseek(in, 7177, SEEK_SET) || fread(M + 0x6400, 1, 39936, in) != 39936) return 2;
    seed = atol(argv[2]) * 2654435761u + 1;
    for (i = 0; i < 20; ++i) rnd();
    memcpy(orig_rooms, M, 65536);
    memcpy(facts, M + FACTS_FIRST, FACTS_SIZE);
    memcpy(looks, M + 0xCF00, 256);
    rules_index();
    Z.pc = 0x9858;
    for (;;) {
        if (!in_game) {
            if (Z.pc == 0x98CE) { Z.pc = 0x9AC4; Z.sp = 0x63F0; in_game = 1; M[0x62D7] = 0xFF; put = got = 0; game.seed = rd16(0xC16D); game.frame = M[0x62D8]; }
            else { if (Z.pc == 0xB53B) skip_call(); else step1(); if (Z.halted) { Z.halted = 0; interrupt(); } continue; }
        }
        switch (Z.pc) {
        case 0xC02C: case 0xB3C3: case 0xB50F: skip_call(); continue;             /* sound, characters */
        case 0xAC64: case 0xB5AF: case 0xBD57: case 0xB110: skip_call(); continue; /* pictures only */
        case 0x9B7E:
            if (pass == 0 && !events[0]) { game.passes = M[0x62D9]; rules_game(); game.seed = rd16(0xC16D); events[0] = 1; e = EV_ROOM; }
            if (!e) e = rules_step();
            if (e == EV_CAUGHT) { e = rules_caught(); if (e != EV_NONE) { puts("ours ends in the cell"); return 1; } e = EV_ROOM; events[2]++; }
            if (e != EV_ROOM) { printf("pass %ld: the original goes to room %02x, ours does not\n", pass, M[0x6297]); return 1; }
            if (mode && !(rnd() & 1)) {         /* somewhere else, at a place that Dan can have */
                do i = rnd() >> 6 & 255; while (!rd16(room_at[i]) || (rnd() & 3 && seen[i]) || i == 0x4B);
                M[0x6297] = i; game.next = i;
            }
            if (mode == 3 && rnd() & 1 && game.parts < 5) {
                M[0x6297] = game.next = 0x8F; M[0xC063] = dan.x = 6; M[0xC062] = dan.y = 0x7B; M[0x6268] = game.carries = 0xFF;
            }
            if (mode == 2) { M[0x6268] = game.carries = rnd() & 64 ? 0xFF : 0; if (rnd() & 32 && game.parts < 4) M[0x6269] = game.parts = game.parts + 1; }
            if (game.next == 0x4B) { events[3]++; e = rules_enter(); printf("seed %s: %ld passes equal, then the way out\n", argv[2], pass); return e != EV_OVER; }
            put = got = 0;
            events[1]++;
            if (!seen[M[0x6297]]++) ++rooms;
            break;
        case 0x9CE4:                            /* the top of a pass */
            if (e == EV_ROOM) { e = rules_enter(); game.passes = M[0x62D9]; }
            if (++pass > passes) goto done;
            if (!hold--) { keys = pick[rnd() >> 8 & 15]; hold = rnd() >> 5 & (keys & 16 ? 7 : 31); if (mode == 3 && !(rnd() & 7)) { keys = 0; hold = 140; } }
            game.keys = keys;
            break;
        case 0xA0A6:
            if (!e) e = rules_step();
            if (e == EV_CAUGHT) e = rules_caught();
            if (e != EV_OVER) { puts("the original ends, ours does not"); return 1; }
            printf("seed %s: %ld passes equal, %d rooms, %d caught, the clock ends\n", argv[2], pass, rooms, events[2]);
            return 0;
        case 0x9D82:                            /* the message with the sector */
            rules_popup(0, 12, 0, 0xF8);
            break;
        case 0x9D8A:                            /* ten minutes */
            rules_clock();
            break;
        }
        step1();
        if (Z.halted) {
            u16 at = Z.pc;
            Z.halted = 0;
            if (at == 0x9EE2 || at == 0x9D0D || at == 0x9D17) {
                e = rules_step();
                if (e) { if (at != 0x9EE2) printf("pass %ld: event %d\n", pass, e); }
                if (trace) printf("%ld %04x room %02x keys %02x dan s%d y%02x x%02x l%02x\n", pass, at, game.room, keys, dan.state, dan.y, dan.x, dan.look);
                if (broken()) { printf("seed %s: %ld passes equal, then the original breaks its map\n", argv[2], pass); return 0; }
                compare();
                if (bad) return 1;
            } else if (at == 0x9D4E) {
                if (e != EV_CAUGHT) { e = rules_step(); if (e != EV_CAUGHT) { printf("pass %ld: Dan is caught in the original only\n", pass); return 1; } }
            }
            interrupt();
            rules_tick();
        }
    }
done:
    printf("seed %s: %ld passes equal, %d rooms, %d moves, %d caught\n", argv[2], pass - 1, rooms, events[1], events[2]);
    return 0;
}
