/* The rules. docs/map.md describes them; the numbers are the original's. */
#include <string.h>
#include "rules/rules.h"

/* Lists and tables in FACT. */
#define JAILS        0xC133
#define DAN_WALKS    0xC1CF
#define TREEN_RIGHT  0xC1D7
#define TREEN_LEFT   0xC1DF
#define DAN_LOOKS    0xC1E7
#define TREEN_LOOKS  0xC1F8
#define NO_FIRE      0xC213
#define GUN_HEIGHTS  0xC226
#define STATES       0xC251
#define BENDS        0xC161
#define MINE_MOVES   0xC28D
#define BARRED       0xC2ED
#define PLACED       0xC2F2
#define LEVEL_LISTS  0xC33D
#define CORNERS      0xC805
#define TIPS         0xC815
#define ROBOT_RIGHT  0xC81D
#define ROBOT_LEFT   0xC825
#define ROBOT_HOPS   0xC82D
#define MEKON_FLOATS 0xC83D
#define MESSAGES     0xC3C8
#define LEVEL_IN_TEXT 0xC429

/* Places in the lists of looks. */
#define L_STAND  0
#define L_LEFT   1
#define L_RIGHT  2
#define L_FALL_L 3
#define L_FALL_R 4
#define L_BENT   6
#define L_BENT2  9
#define L_LAND_L 11
#define L_LAND_R 12

#define SOUND_TAKE  0xC845
#define SOUND_SHOT  0xC84A
#define SOUND_OUCH  0xC84F
#define SOUND_CRUSH 0xC854
#define SOUND_BREAK 0xC859
#define SOUND_TREEN 0xC85E

#define ROOM_FIRST 0x0E
#define ROOM_LAST  0x3F
#define ROOM_OUT   0x4B
#define ROOM_KEY   0x8F

static body_t *me;              /* who moves now */
static uint16_t mine_looks;     /* and that one's list of looks */
#define LOOK(n) FACT(mine_looks + (n))

/* --- small things ----------------------------------------------------------*/

uint8_t rules_rnd(void)
{
    game.seed = game.seed * 41 + 1;
    return (uint8_t)(game.seed >> 8);
}

static uint8_t bit_of(uint8_t n)
{
    return 0x80 >> (n & 7);
}

static uint8_t bcd_add(uint8_t a, uint8_t b, uint8_t *carry)
{
    uint8_t low = (a & 15) + (b & 15) + *carry, high = (a >> 4) + (b >> 4);

    if (low > 9) {
        low -= 10;
        ++high;
    }
    *carry = high > 9;
    if (high > 9)
        high -= 10;
    return (uint8_t)(high << 4) | low;
}

void rules_score(uint16_t bcd)
{
    uint8_t c = 0;

    game.score[2] = bcd_add(game.score[2], (uint8_t)bcd, &c);
    game.score[1] = bcd_add(game.score[1], (uint8_t)(bcd >> 8), &c);
    game.score[0] = bcd_add(game.score[0], 0, &c);
}

static void sound(uint16_t at)
{
    if (noise_n != NOISES)
        noises[noise_n++] = at;
}

void rules_say(uint8_t message)
{
    uint8_t n;

    for (n = 0; n != 6; ++n)
        if (game.queue[n] == 0xFF) {
            game.queue[n] = message;
            game.queue[n + 1] = 0xFF;
            return;
        }
}

/* A tip shows once in a game. */
static void tip(uint8_t n)
{
    uint8_t b = bit_of(n);

    if (game.told & b)
        return;
    game.told |= b;
    rules_say(FACT(TIPS + n));
}

static void set_state(body_t *b, uint8_t s)
{
    b->state = s;
    b->can = FACT(STATES + s);
}

static uint8_t *cell(uint8_t y, uint8_t x)
{
    return flags + (((uint16_t)(y & 0xF8) << 2) + (x & 31));
}

/* --- the room --------------------------------------------------------------*/

void rules_index(void)
{
    uint16_t at = 0x6600;
    uint8_t n = 0;

    do {
        object_at[n] = at;
        at += 2 + (ORIG(at) | (uint16_t)ORIG(at + 1) << 8);
    } while (++n);
    ++at;
    do {
        room_at[n] = at;
        at += 2 + (ORIG(at) | (uint16_t)ORIG(at + 1) << 8);
    } while (++n);
}

/* The high byte of a place has the row in bits 0 and 1, the tile set in bit 6 and
 * whether it is solid in bit 7. */
void rules_object(uint8_t object, uint16_t place)
{
    uint16_t from = object_at[object], at = place & 0x3FF;
    uint16_t n = ORIG(from) | (uint16_t)ORIG(from + 1) << 8;
    uint8_t flag = (uint8_t)(place >> 8), t;

    flag = (flag >> 2 & SET_B) | (flag >> 1 & SOLID);
    from += 2;
    while (n && at < 640) {
        t = ORIG(from);
        ++from;
        if (t) {
            tiles[at] = t;
            flags[at] = (flags[at] & 0xCF) | flag;
            ++at;
        } else {
            t = ORIG(from);
            ++from;
            at += t ? t : 256;
            --n;
        }
        --n;
    }
}

static uint8_t things_n;

/* Bars that a part of the key has opened are not there. */
static uint8_t is_open(uint8_t object)
{
    uint8_t n;

    if (object != 0xAA && object != 0xAB)
        return 0;
    for (n = 0; n != game.parts; ++n)
        if (FACT(BARRED + n) == game.room)
            return 1;
    return 0;
}

static void build(uint8_t room)
{
    uint16_t at = room_at[room], place;
    uint16_t n = ORIG(at) | (uint16_t)ORIG(at + 1) << 8;
    uint8_t object;
    thing_t *t;

    at += 2;
    for (; n; n -= 3, at += 3) {
        object = ORIG(at);
        if (is_open(object))
            continue;
        place = ORIG(at + 1) | (uint16_t)ORIG(at + 2) << 8;
        if (object == 0xFF) {
            build((uint8_t)place);
            continue;
        }
        if (object >= 0xC8 && object < 0xD6 && !(object & 1)) {
            t = &things[things_n];
            t->y = (uint8_t)(place >> 2) & 0xF8;
            t->x = ((uint8_t)place & 31) | (uint8_t)((object - 0xC8) << 4);
            t->at = at;
            if (things_n != THINGS - 1)
                ++things_n;
        }
        rules_object(object, place);
    }
}

static void fronts(uint16_t at, uint8_t rows, uint8_t cols)
{
    uint8_t n;

    for (; rows; --rows, at += 32)
        for (n = 0; n != cols; ++n)
            if (tiles[at + n] < 8)
                flags[at + n] &= (uint8_t)~FRONT;
            else
                flags[at + n] |= FRONT;
}

static void changed(uint16_t at, uint8_t rows, uint8_t cols)
{
    dirty_t *d = &dirty[dirty_n];

    if (dirty_n == DIRTY)
        return;
    ++dirty_n;
    d->at = at;
    d->rows = rows;
    d->cols = cols;
}

/* A thing is shot or taken: its room keeps it that way. */
static void remove_thing(thing_t *t)
{
    uint8_t *c = cell(t->y, t->x), kind = t->x >> 5, rows;
    uint16_t place;

    if (kind) {
        for (rows = kind == T_FLOOR_GUN || kind == T_ENERGY ? 1 : 2; rows; --rows, c += 32) {
            c[0] &= 0x3F;
            c[1] &= 0x3F;
        }
    }
    ORIG(t->at) |= 1;
    ORIG(t->at + 2) &= 0x7F;
    place = ORIG(t->at + 1) | (uint16_t)ORIG(t->at + 2) << 8;
    rules_object(ORIG(t->at), place);
    place &= 0x3FF;
    rows = kind == T_GUN ? 2 : kind == T_FLOOR_GUN ? 1 : 2;
    fronts(place, rows, kind == T_GUN ? 5 : 2);
    changed(place, rows, kind == T_GUN ? 5 : 2);
    do
        t[0] = t[1];
    while ((t++)->y != 0xFF);
}

/* Where a Treen can come in: a floor with four free rows over it, on each side. */
static void doors(void)
{
    uint8_t side, rows, n, solid, high, *d = game.doors, found, x;
    const uint8_t *c;

    memset(d, 0xFF, 8);
    for (side = 0; side != 2; ++side) {
        c = flags + (side ? 0x98 : 0x82);
        x = side ? 31 : 0;
        found = 0;
        for (high = 0, rows = 14; rows; --rows, c += 32) {
            solid = 0;
            for (n = 0; n != 6; ++n)
                if (c[n] & SOLID)
                    ++solid;
            if (!solid)
                ++high;
            if (high >= 4 && solid == 6) {
                d[side * 4 + found] = (uint8_t)((uint16_t)(c - flags) >> 2) & 0xF8;
                d[side * 4 + found + 1] = x;
                found += 2;
                if (found == 4)
                    break;
                high = 0;
                ++rows;             /* the original looks one row further then */
                continue;
            }
            if (solid)
                high = 0;
        }
    }
}

static uint8_t treen_lives(void)
{
    return game.living[game.room >> 3] & bit_of(game.room);
}

static void all_live(void)
{
    memset(game.living, 0xFF, 32);
    game.living[0x35 >> 3] &= (uint8_t)~bit_of(0x35);
    game.living[0x32 >> 3] &= (uint8_t)~bit_of(0x32);
    game.living[0xF1 >> 3] &= (uint8_t)~bit_of(0xF1);
}

/* Rooms of a level are in a list: a count, then the rooms. */
static void find_level(void)
{
    uint16_t at = LEVEL_LISTS;
    uint8_t level, n, found;

    for (level = '1'; level != '6'; ++level) {
        found = 0;
        for (n = FACT(at), ++at; n; --n, ++at)
            if (FACT(at) == game.room)
                found = 1;
        if (found) {
            if (level != game.level) {
                game.level = level;
                FACT(LEVEL_IN_TEXT) = level;    /* the last letter of message 3 */
                rules_say(3);
            }
            return;
        }
    }
}

/* --- where somebody can go -------------------------------------------------*/

static uint8_t new_y;

/* Down by n + 4 lines at most, to the first floor. 1: no floor. */
static uint8_t go_down(uint8_t n)
{
    uint8_t y = me->y, w = WIDTH(me->look), k, *c = cell(y, me->x);

    for (n += 4; n; --n) {
        if (y >= 0x97)
            break;
        ++y;
        if (y & 7)
            continue;
        c += 32;
        for (k = 0; k != w; ++k)
            if (c[k] & SOLID) {
                --y;
                new_y = y - 4;
                return 0;
            }
    }
    new_y = y - 4;
    return !n;
}

/* Up by n lines at most. 1: no ceiling. */
static uint8_t go_up(uint8_t n)
{
    uint8_t h = HEIGHT(me->look), y = me->y + 1 - h, w = WIDTH(me->look), k, was, *c = cell(y, me->x), free = 1;

    do {
        if (!y) {
            free = 0;
            break;
        }
        was = y--;
        if (was & 7)
            continue;
        c -= 32;
        for (k = 0; k != w; ++k)
            if (c[k] & SOLID) {
                ++y;
                free = 0;
                goto out;
            }
    } while (--n);
out:
    new_y = h + y - 1;
    return free;
}

static uint8_t go(uint8_t n)
{
    return n & 0x80 ? go_up((uint8_t)-n) : go_down(n);
}

/* 1: the column beside somebody is free. */
static uint8_t column_free(uint8_t x)
{
    uint8_t n = HEIGHT(me->look) >> 3, *c;

    if (x >= 32)
        return 0;
    c = cell(me->y, x);
    if ((me->y + 1) & 7)
        ++n;
    for (; n; --n, c -= 32)
        if (*c & SOLID)
            return 0;
    return 1;
}

static uint8_t step_look(void)
{
    return FACT(me->walk + (me->step & 7));
}

/* A step. 0: done, 1: something is in the way, 2: the edge of the room is there. */
static uint8_t walk_left(void)
{
    uint8_t v;

    for (;;) {
        ++me->step;
        v = step_look();
        if (v & 0x80)
            continue;
        if (v < 0x40) {
            me->look = v;
            return 0;
        }
        if (!column_free(me->x - 1))
            break;
        --me->x;
    }
    do
        --me->step;
    while (step_look() >= 0x40);
    return me->x ? 1 : 2;
}

static uint8_t walk_right(void)
{
    uint8_t v;

    for (;;) {
        ++me->step;
        v = step_look();
        if (v & 0x80)
            continue;
        if (v < 0x40) {
            me->look = v;
            return 0;
        }
        if (!column_free(me->x + WIDTH(me->look)))
            break;
        ++me->x;
    }
    do
        --me->step;
    while (step_look() >= 0x40);
    return ((WIDTH(step_look()) - 1 + me->x) & 31) == 31 ? 2 : 1;
}

/* How many columns under somebody are solid. */
static uint8_t floor_under(void)
{
    const uint8_t *c = cell(me->y + 8, me->x);
    uint8_t w = WIDTH(me->look), n = 0;

    for (; w; --w, ++c)
        if (*c & SOLID)
            ++n;
    return n;
}

/* The marks of a lift beside somebody's head: C_UP and C_DOWN for a way up and down.
 * Two other marks count only for a lift that comes to its stop. */
#define STOP_UP   0x80
#define STOP_DOWN 0x40
static uint8_t lift_marks(void)
{
    uint8_t m = 0, h = HEIGHT(me->look);
    const uint8_t *t;

    if (me->y < h)
        return 0;
    t = tiles + (cell(me->y - h, me->x + WIDTH(me->look)) - flags);
    if (t[0] == 0xFF || t[1] == 0xFF)
        m = C_UP;
    if (t[0] == 0xB0 || t[1] == 0xB0)
        m |= STOP_UP;
    if (t[32] == 0xFE || t[33] == 0xFE)
        m |= C_DOWN;
    if (t[32] == 0xF8 || t[33] == 0xF8)
        m |= STOP_DOWN;
    return m;
}

/* These three start a move and answer 1 when they do. */
static uint8_t starts_lift(void)
{
    uint8_t m;

    if (!(me->want & (C_UP | C_DOWN)))
        return 0;
    m = lift_marks() & me->want;
    if (!m)
        return 0;
    me->want = m & (C_UP | C_DOWN);
    set_state(me, S_LIFT);
    return 1;
}

static uint8_t starts_jump(void)
{
    if (!(me->want & C_UP))
        return 0;
    if (floor_under() < 2 && !(me->want & (C_LEFT | C_RIGHT)))
        return 0;
    set_state(me, S_JUMP);
    return 1;
}

static uint8_t starts_crouch(void)
{
    if (!(me->want & C_DOWN) || floor_under() < 3)
        return 0;
    me->bend = 0;
    set_state(me, S_CROUCH);
    return 1;
}

static uint8_t starts_fall(void)
{
    if (me->y < 0x93 && !go_down(1))
        return 0;
    set_state(me, S_FALL);
    return 1;
}

/* --- shots -----------------------------------------------------------------*/

static uint8_t in_list(uint16_t at, uint8_t v)
{
    uint8_t n = FACT(at);

    for (; n; --n)
        if (FACT(++at) == v)
            return 1;
    return 0;
}

static void fire(void)
{
    shot_t *s;
    uint8_t n, x, a;
    uint16_t at;

    if (!(me->want & 15) && !(me->can & CAN_STAND))
        me->look = me->left ? LOOK(L_LEFT) : LOOK(L_RIGHT);
    if (in_list(NO_FIRE, me->look))
        return;
    for (n = 0, s = shots; s->way; ++s)
        if (++n == SHOTS)
            return;
    x = me->x & 31;
    if (me->left) {
        if (!x)
            return;
        s->way = 0x81;
    } else {
        x += WIDTH(me->look) - 1;
        if (x >= 31)
            return;
        s->way = 1;
    }
    s->x = s->x1 = s->x2 = s->x3 = x | 0x40;
    s->colour = (rules_random() & 2) + 5;
    a = me->y;
    for (at = GUN_HEIGHTS + 1, n = FACT(GUN_HEIGHTS); n; n -= 2, at += 2)
        if (FACT(at) == me->look) {
            a -= FACT(at + 1) & 0x7F;
            break;
        }
    s->y = a;
    sound(SOUND_SHOT);
    if (me == &dan) {
        a = game.ammo--;
        if (a < 20) {               /* the last ones do not go far */
            s->range = a;
            return;
        }
    }
    s->range = (rules_random() & 15) + 6;
}

/* Dan's gun fires on every second pass. */
static void trigger(void)
{
    uint8_t n = 0;

    if (me->want & C_FIRE && game.ammo)
        n = game.gun;
    game.gun = n + 1;
    if (game.gun < 2)
        return;
    game.gun = 0;
    fire();
}

static void break_thing(uint8_t y, uint8_t x)
{
    thing_t *t = things;

    for (; t->y != 0xFF; ++t)
        if ((uint8_t)(y - t->y) < 16 && (uint8_t)(x - (t->x & 31)) < 5) {
            flashes = 2;
            sound(SOUND_BREAK);
            remove_thing(t);
            return;
        }
}

static void move_shots(void)
{
    shot_t *s = shots;
    uint8_t n, x, f;

    for (n = SHOTS; n; --n, ++s) {
        if (!s->way)
            continue;
        s->x3 = s->x2;
        s->x2 = s->x1;
        s->x1 = s->x;
        x = s->x &= (uint8_t)~0x40;
        if (!(x & 0x80)) {
            f = 1;
            if (!(x & 0x20)) {
                --s->range;
                if (!(s->range & 0x80)) {
                    x += s->way & 0x80 ? -1 : 1;
                    if (x && x < 31) {
                        f = *cell(s->y, x) & SOLID;
                        if (f)
                            break_thing(s->y, x);
                        else
                            s->x = x;
                    }
                }
            }
            if (f) {
                s->x = (s->x | 0x80) & (uint8_t)~0x20;
                s->x1 &= (uint8_t)~0x20;
            }
        }
        if (s->x3 & 0x80)
            s->way = 0;
    }
}

/* 1: a shot is in somebody. It goes no further. */
static uint8_t is_shot(void)
{
    shot_t *s = shots;
    uint8_t n, h = HEIGHT(me->look), w = WIDTH(me->look);

    for (n = SHOTS; n; --n, ++s)
        if (s->way && !(s->x & 0x80) && (uint8_t)(me->y - s->y) < h && (uint8_t)((s->x & 31) - me->x) < w) {
            s->x |= 0x20;
            return 1;
        }
    return 0;
}

/* --- mines, from guns and robots -------------------------------------------*/

static void move_mine(mine_t *m)
{
    m->y += FACT(MINE_MOVES + 2 * m->way);
    m->x += FACT(MINE_MOVES + 1 + 2 * m->way);
}

static void launch(uint8_t y, uint8_t x)
{
    mine_t *m = mines;
    uint8_t n, kind = x >> 5;

    if (x & 0x80)
        return;
    for (n = 0; m->kind; ++m)
        if (++n == MINES)
            return;
    m->y = y & 0xF8;
    m->x = x & 31;
    m->kind = kind | 8;
    switch (kind) {
    case T_GUN:
        m->x += 2;
        n = rules_random() & 3;
        m->way = n ? n + 2 : 3;
        move_mine(m);
        break;
    case T_GUN2:
        m->y += 8;
        m->way = 6;
        break;
    case T_GUN3:
        m->way = 2;
        m->y += 8;
        ++m->x;
        break;
    default:
        n = rules_rnd() & 4;
        m->way = n | 2;
        if (!n)
            ++m->x;
    }
}

static void guns_fire(void)
{
    thing_t *t = things;
    uint8_t n;

    if (rules_rnd() & 3 || t->y == 0xFF)
        return;
    for (n = rules_random() & 7; n && t[1].y != 0xFF; --n)
        ++t;
    launch(t->y, t->x);
}

static void move_mines(void)
{
    mine_t *m = mines;
    uint8_t n, f;

    for (n = MINES; n; --n, ++m) {
        if (!m->kind)
            continue;
        m->kind &= 0x7F;
        move_mine(m);
        if (m->x >= 32 || m->y >= 0x90) {
            m->kind = 0;
            continue;
        }
        f = *cell(m->y, m->x);
        if (f & SOLID)
            m->kind = 0;
        else if (!(f & FRONT))
            m->kind |= 0x80;
    }
}

/* Each mine in Dan takes energy, as long as it is there. */
static void mines_hurt(void)
{
    mine_t *m = mines;
    uint8_t n, h = HEIGHT(dan.look), w = WIDTH(dan.look);

    for (n = MINES; n; --n, ++m)
        if (m->kind && (uint8_t)(dan.y - m->y) < h && (uint8_t)(m->x - dan.x) < w)
            game.change += 3;
}

/* --- things on the floor ---------------------------------------------------*/

/* After a jump, a fall or a robot's hop: floor guns are crushed, and Dan takes things. */
static void on_things(void)
{
    thing_t *t = things;
    uint8_t kind;

    for (; t->y != 0xFF; ++t) {
        kind = t->x >> 5;
        if (kind == T_FLOOR_GUN && (uint8_t)(me->y - t->y) >= 0xFA && (uint8_t)(me->x - (t->x & 31) + 3) < 5) {
            me->jump = 1;
            tip(4);
            flashes = 2;
            sound(SOUND_CRUSH);
            rules_score(0x0075);
            break;
        }
        if (me != &dan || kind < T_ENERGY || (uint8_t)(me->x - (t->x & 31) + 2) >= 4 || (uint8_t)(me->y - t->y + 16) >= 33)
            continue;
        if (kind == T_ENERGY) {
            game.change |= 0x80;
            sound(SOUND_TAKE);
            tip(2);
            break;
        }
        if (kind == T_AMMO) {
            game.ammo = 64;
            sound(SOUND_TAKE);
            tip(1);
            break;
        }
        if (game.carries)
            continue;
        flashes = 32;
        game.carries = 0xFF;
        rules_say(10);
        rules_score(0x0500);
        if (!game.parts)
            game.face_text = 0x1D;
        break;
    }
    if (t->y != 0xFF)
        remove_thing(t);
}

/* --- the states ------------------------------------------------------------*/

static void set_walk(uint16_t row)
{
    me->walk = row;
    me->look = FACT(row);
    me->step = 0;
}

static void stand(uint8_t s)
{
    me->look = step_look();
    set_state(me, s);
}

static void treen_starts(void)
{
    me->want = (me->want & 0xFC) | (me->left ? C_LEFT : C_RIGHT);
    set_walk(me->left ? TREEN_LEFT : TREEN_RIGHT);
}

static void treen_looks(uint8_t v)
{
    me->left = v & 0x40;
    treen_starts();
}

static void treen_turns(void)
{
    me->walk = me->left ? TREEN_RIGHT : TREEN_LEFT;
    me->want ^= C_LEFT | C_RIGHT;
    me->left ^= 0x40;
    me->look = LOOK(L_STAND);
}

static uint8_t doors_at(uint8_t right)
{
    const uint8_t *d = game.doors + (right ? 4 : 0);

    if (d[0] == 0xFF || (d[2] != 0xFF && rules_random() & 2))
        d += 2;
    if (d[0] == 0xFF)
        return 0;
    me->y = d[0] - 5;
    me->x = right ? d[1] + 1 - WIDTH(me->look) : d[1];
    return 1;
}

static void state_jump(void)
{
    uint8_t free;

    me->look = step_look();
    free = go(me->jump - 4);
    me->y = new_y;
    if (free) {
        if (++me->jump != 9)
            return;
        if (me == &dan)
            on_things();
        if (go_down(2)) {
            me->jump = 3;
            set_state(me, S_FALL);
        } else
            set_state(me, S_WALK);
    } else if (me->jump < 4) {      /* the ceiling */
        me->jump = 3;
        set_state(me, S_FALL);
    } else
        set_state(me, S_WALK);
}

static void state_lift(void)
{
    game.lift |= 1;
    if (++me->jump >= 8) {
        --me->jump;
        if (!(me->y & 4) && lift_marks()) {
            set_state(me, S_WALK);
            game.lift &= 0xFE;
            return;
        }
    }
    me->look = LOOK(L_STAND);
    if (me->want & C_UP) {
        if ((uint8_t)(HEIGHT(me->look) + 4) < me->y) {
            me->y -= 4;
            return;
        }
        me->leaves = 6;
    } else {
        if (me->y + 4 < 0x98) {
            me->y += 4;
            return;
        }
        me->leaves = 7;
    }
    game.lift &= 0xFE;
}

static void state_crouch(void)
{
    uint8_t v = FACT(BENDS + me->bend);

    ++me->bend;
    if (v & 0x80) {
        set_state(me, S_WALK);
        me->look = step_look();
        return;
    }
    me->look = v;
    if ((v == LOOK(L_BENT) || v == LOOK(L_BENT2)) && me->want & C_DOWN)
        --me->bend;
}

static void state_fall(void)
{
    uint8_t free, d;

    if (++me->jump >= 7)
        me->look = me->left ? LOOK(L_FALL_L) : LOOK(L_FALL_R);
    free = go_down(me->jump);
    me->y = new_y;
    if (free)
        return;
    if (me->y >= 0x93) {
        me->leaves = 7;
        game.lift &= 0xFE;
        return;
    }
    if (me == &dan)
        on_things();
    d = me->jump;
    if (d >= 13 && !lift_marks()) {
        game.caught = 0x80;
        me->jump = 0;
        return;
    }
    if (floor_under() < 2 || me->jump < 7) {
        set_state(me, S_WALK);
        return;
    }
    me->look = me->left ? LOOK(L_LAND_L) : LOOK(L_LAND_R);
    me->jump = 0;
    set_state(me, S_LAND);
}

/* Moves the count of a state. 1: bit b of it is set now. */
static uint8_t counts(uint8_t b)
{
    return ++me->jump & b;
}

static void state_treen(void)
{
    uint8_t d, r;

    if (!me->left ? dan.x < me->x : dan.x > me->x) {    /* Dan is behind */
        d = me->left ? dan.x - me->x : me->x - dan.x;
        if (d >= 10 && !(rules_random() & 7))
            treen_turns();
    }
    r = rules_random();
    if ((r & 0x3C) == 0x3C && (me->left ? dan.x < me->x : dan.x >= me->x) && (uint8_t)(dan.y - me->y + 40) < 80) {
        if ((uint8_t)(dan.x - me->x + 5) < 11)
            return;
        if (me->look == LOOK(L_STAND))
            return;
        if (WIDTH(me->look) != floor_under() || game.frame & 2) {
            fire();
            return;
        }
        if (rules_random() & 8) {
            me->look = me->left ? LOOK(L_LEFT) : LOOK(L_RIGHT);
            me->jump = me->want = 0;
            set_state(me, S_AIM);
        } else {
            me->bend = me->left ? 4 : 8;
            me->want |= C_DOWN;
            set_state(me, S_KNEEL);
        }
        return;
    }
    if (!(me->want & (C_LEFT | C_RIGHT)))
        treen_looks(rules_random());
}

/* A Treen comes in when its room has one left. */
static void treen_comes(void)
{
    if ((uint8_t)(dan.x - 5) >= 22 || rules_rnd() & 15 || !treen_lives())
        return;
    me->left = game.frame << 5 & 0x40;
    treen_starts();
    if (!doors_at(!!me->left))
        return;
    me->state = S_WALK;
    treen_starts();
}

static void act(void)
{
    uint8_t v;

    switch (me->state) {
    case S_NONE:
        if (me == &dan)
            set_state(me, S_WALK);
        else
            treen_comes();
        break;
    case S_WALK:
        if (me != &dan)
            state_treen();
        break;
    case S_JUMP:
        state_jump();
        break;
    case S_LIFT:
        state_lift();
        break;
    case S_CROUCH:
        state_crouch();
        break;
    case S_FALL:
        state_fall();
        break;
    case S_LAND:
        me->look = me->left ? LOOK(L_LAND_L) : LOOK(L_LAND_R);
        if (counts(4))
            stand(S_WALK);
        break;
    case S_HIT:
        v = FACT(me->fall);
        ++me->fall;
        if (v & 0x80) {
            me->leaves = 8;
            set_state(me, me->was);
        } else
            me->look = v;
        break;
    case S_TURN:
    case S_TURN2:
        set_state(me, me->state + 1);
        break;
    case S_TURN3:
        stand(S_WALK);
        break;
    case S_AIM:
        if (counts(4))
            set_state(me, S_FIRE);
        break;
    case S_FIRE:
        me->want = C_FIRE;
        fire();
        if (dan.want & 31 && game.frame & 8) {
            me->jump = 0;
            set_state(me, S_LOWER);
        }
        break;
    case S_LOWER:
        if (counts(8)) {
            treen_starts();
            me->jump = 0;
            set_state(me, S_WALK);
        }
        break;
    case S_KNEEL:
        if (counts(2))
            set_state(me, S_KNEEL2);
        break;
    case S_KNEEL2:
        me->want |= C_DOWN;
        state_crouch();
        if (me->look == LOOK(L_BENT) || me->look == LOOK(L_BENT2)) {
            me->jump = 0;
            me->want |= C_FIRE;
            set_state(me, S_KNEEL_FIRE);
        }
        break;
    case S_KNEEL_FIRE:
        if (me->jump == 5)
            fire();
        if (counts(8)) {
            me->want &= (uint8_t)~C_DOWN;
            set_state(me, S_CROUCH);
        }
        break;
    case S_FOLLOW:
        v = me->jump;
        me->jump = v - 4;
        if (v < 4) {
            me->jump = 0x63;
            set_state(me, me->was);
        }
        break;
    }
}

/* --- Dan -------------------------------------------------------------------*/

/* 1: Dan looks that way already. */
static uint8_t faces(uint8_t left)
{
    if (dan.left == left)
        return 1;
    dan.left = left;
    set_state(&dan, S_TURN);
    dan.look = 5;
    dan.want = 0;
    return 0;
}

static void move_dan(void)
{
    uint8_t v;

    me = &dan;
    mine_looks = DAN_LOOKS;
    dan.leaves = 0;
    dan.can = FACT(STATES + dan.state);
    if (dan.can & CAN_STEER)
        dan.want = (dan.want & (uint8_t)~C_FIRE) | (game.keys & C_FIRE);
    else
        dan.want = game.keys;
    if (!(dan.can & CAN_STAND)) {
        dan.jump = 0;
        if (!starts_fall() && !starts_lift() && !starts_jump())
            starts_crouch();
        if (!(dan.can & CAN_STAND) && floor_under() < 3 && !(dan.want & (C_LEFT | C_RIGHT)))
            dan.want |= dan.left ? C_LEFT : C_RIGHT;    /* nobody stands on an edge */
    }
    if (!(dan.can & CAN_WALK)) {
        v = dan.want & (C_LEFT | C_RIGHT);
        if (v == C_RIGHT) {
            if (faces(0) && walk_right() == 2)
                dan.leaves = 5;
        }
        v = dan.want & (C_LEFT | C_RIGHT);
        if (v == C_LEFT) {
            if (faces(0x40) && walk_left() == 2)
                dan.leaves = 4;
        }
    }
    if (!(dan.can & CAN_HURT)) {
        mines_hurt();
        if (is_shot()) {
            sound(SOUND_OUCH);
            dan.was = dan.state;
            set_state(&dan, S_HIT);
            game.change += 2;
            dan.fall = dan.look == LOOK(L_BENT) ? 0xC1C5 : 0xC1BB;
        }
    }
    act();
    if (!(dan.can & CAN_FIRE))
        trigger();
    if (!(dan.can & CAN_STAND) && game.idle == 99)
        dan.look = (game.frame & 0xC0) == 0xC0 ? 0x0F : 0x0E;
}

/* --- Treens ----------------------------------------------------------------*/

/* A Treen at a wall jumps when it is a low one, and turns when it is not. */
static void treen_meets(uint8_t x)
{
    const uint8_t *c = cell(me->y, me->x + x);

    if (*c & SOLID && !((c[-32] | c[-64] | c[-96]) & SOLID))
        set_state(me, S_JUMP);
    else
        treen_turns();
}

static void treen_goes(uint8_t way)
{
    me->leaves = way;
    me->state = S_NONE;
}

static void treen_moves(void)
{
    uint8_t v;

    if ((uint8_t)(dan.y - me->y + 30) < 60 && (uint8_t)(dan.x - me->x + 1) < 3
        && !(FACT(STATES + dan.state) & CAN_HURT)) {
        if (game.level < '3')
            game.change = (game.change & 0x80) | 16;
        else
            game.caught = 0x88;
    }
    v = me->want & (C_LEFT | C_RIGHT);
    if (v == C_LEFT) {
        v = walk_left();
        if (v == 2)
            treen_goes(4);
        else if (v)
            treen_meets(0xFF);
    } else if (v == C_RIGHT) {
        v = walk_right();
        if (v == 2)
            treen_goes(5);
        else if (v)
            treen_meets(WIDTH(me->look));
    }
}

static void do_treen(body_t *b)
{
    uint8_t r;

    me = b;
    mine_looks = TREEN_LOOKS;
    me->can = FACT(STATES + me->state);
    me->leaves = 0;
    if (!me->state)
        goto acts;
    if (!(me->can & CAN_STAND)) {
        me->jump = 0;
        if (starts_fall())
            goto acts;
        if (me->want & (C_LEFT | C_RIGHT) && (uint8_t)((me->x + 4) & 31) >= 8 && floor_under() == 1) {
            if (rules_random() & 0x60) {
                treen_turns();
                goto out;
            }
            me->want |= C_UP;
            if (starts_jump())
                goto moves;
        }
        r = rules_random();
        if ((r & 31) >= 24) {
            me->want = (me->want & 0xF3) | (game.frame & (C_UP | C_DOWN));
            if (dan.y != me->y) {
                me->want = (me->want & 0xF3) | (dan.y < me->y ? C_UP : C_DOWN);
                starts_lift();
            }
        }
    }
moves:
    if (!(me->can & CAN_WALK))
        treen_moves();
    if (!me->leaves && !(me->can & CAN_HURT) && is_shot()) {
        if (rules_rnd() & 3)
            game.living[game.room >> 3] &= (uint8_t)~bit_of(game.room);
        me->was = S_NONE;
        set_state(me, S_HIT);
        rules_score(0x0050);
        sound(SOUND_TREEN);
        me->fall = me->left ? 0xC16F : 0xC179;
    }
acts:
    act();
out:
    if (me->leaves & 0xFC)
        set_state(me, S_NONE);
}

/* --- robots, and the Mekon -------------------------------------------------*/

static void robot_walks(void)
{
    me->walk = me->left ? ROBOT_LEFT : ROBOT_RIGHT;
    me->look = step_look();
}

/* 1: it is still there. */
static uint8_t robot_hops(void)
{
    uint8_t v = FACT(ROBOT_HOPS + me->jump);

    if (v != 0x80) {
        go(v);
        me->y = new_y;
        ++me->jump;
        return 1;
    }
    v = go_down(4);
    me->y = new_y;
    if (v)
        return 1;
    if (me->y >= 0x93)
        return 0;
    if (me->bend)
        on_things();
    me->jump = 0;
    return 1;
}

static void do_robot(body_t *b)
{
    uint8_t v;

    me = b;
    if (!me->state) {
        if (rules_random() & 0x38)
            return;
        me->jump = me->bend = me->step = 0;
        me->left = rules_random() & 0x40;
        if (!doors_at(!!me->left))
            return;
        robot_walks();
        me->state = S_WALK;
        return;
    }
    if (me->bend)
        --me->bend;
    else {
        v = me->left ? walk_left() : walk_right();
        if (v == 2) {
            me->state = me->left = 0;
            return;
        }
        if (v) {
            me->left ^= 0x40;
            robot_walks();
        }
        if ((uint8_t)(me->x - 5) < 22 && !me->jump && !(rules_random() & 31)) {
            me->left ^= 0x40;
            robot_walks();
        }
    }
    if (is_shot())
        me->bend = 63;
    if (!me->bend && me->look == 0x32)
        launch(me->y - 12, me->x - 1);
    if (!robot_hops())
        me->state = me->left = 0;
}

static void do_second(void)
{
    if (game.level == '3' || game.level == '4')
        do_robot(&second);
    else if (game.room != ROOM_LAST)
        do_treen(&second);
    else {
        me = &second;
        if (!me->state) {
            me->state = S_WALK;
            me->y = 0x7A;
            me->x = 0x17;
            set_walk(MEKON_FLOATS);
        }
        if (!(++me->bend & 3))
            walk_right();
    }
}

/* --- the panel -------------------------------------------------------------*/

static void energy(void)
{
    if (!game.change)
        return;
    if (game.change & 0x80) {
        if (game.energy == 103)
            game.change = 0;
        else
            ++game.energy;
        return;
    }
    --game.change;
    if (!game.energy) {
        game.caught = 0x85;
        game.change = 0;
    } else
        --game.energy;
}

/* The talker comes for a message of his own, when no other is there. */
static void face(void)
{
    switch (game.face) {
    case 0:
        if (game.face_text == 0xFF || game.queue[0] != 0xFF || popups[0].phase)
            return;
        game.face = 1;
        game.face_time = 30;
        return;
    case 1:
        if (--game.face_time)
            return;
        game.face = 2;
        game.face_time = 12;
        rules_say(game.face_text);
        return;
    case 2:
        if (--game.face_time)
            return;
        game.face = 3;
        game.face_time = 25;
        return;
    case 3:
        if (--game.face_time)
            return;
        game.face = 4;
        game.face_time = 30;
        return;
    default:
        if (--game.face_time)
            return;
        game.face = 0;
        game.face_text = 0xFF;
    }
}

static uint8_t bcd_less(uint8_t v)
{
    return v - (v & 15 ? 1 : 7);
}

void rules_clock(void)
{
    if (--game.parts50)
        return;
    game.parts50 = 50;
    if (game.seconds) {
        game.seconds = bcd_less(game.seconds);
        return;
    }
    ++game.change;                  /* a minute costs energy */
    if (game.minutes) {
        game.minutes = bcd_less(game.minutes);
        if (game.minutes == 0x50)
            game.face_text = 0x15;
        else if (game.minutes == 0x20)
            game.face_text = 0x23;
    } else if (game.hours) {
        game.hours = bcd_less(game.hours);
        game.minutes = 0x59;
    } else {
        ++game.over;
        return;
    }
    game.seconds = 0x59;
}

void rules_tick(void)
{
    ++game.frame;
    rules_clock();
}

/* --- messages --------------------------------------------------------------*/

void rules_popup(uint8_t slot, uint8_t message, uint16_t at, uint8_t look)
{
    popup_t *p = &popups[slot];
    uint16_t text = MESSAGES;
    uint8_t w, h, x;

    for (; message; --message)
        text += 2 + (uint16_t)FACT(text) * FACT(text + 1);
    w = FACT(text);
    h = FACT(text + 1);
    if (w >= 31)
        return;
    x = (uint8_t)at & 31;
    if (x + w > 29)
        at -= x + w - 30;
    /* It ends at row 19: a corner at the bottom has its height taken off. */
    at += (uint16_t)(h + 1) << 5;
    while (at >= 0x280)
        at -= 32;
    p->text = text;
    p->at = at - ((uint16_t)(h + 1) << 5);
    p->look = look;
    p->time = (rules_rnd() & 15) + 50;
    p->phase = look & 0x80 ? 2 : 1;
}

void rules_popups(void)
{
    popup_t *p = popups;
    uint8_t n, m, k;

    for (n = 0; n != POPUPS; ++n, ++p) {
        switch (p->phase) {
        case 0:
            m = game.queue[0];
            if (m == 0xFF)
                break;
            for (k = 0; k != 7 && game.queue[k] != 0xFF; ++k)
                game.queue[k] = game.queue[k + 1];
            k = (game.frame & 1) | n << 1;
            rules_popup(n, m, FACT(CORNERS + 2 * k) | (uint16_t)FACT(CORNERS + 1 + 2 * k) << 8, 0x78);
            break;
        case 1:
            p->phase = 2;
            break;
        case 2:
            if (!--p->time)
                p->phase = 3;
            break;
        default:
            p->phase = 0;
        }
    }
}

void rules_popups_off(void)
{
    popups[0].phase = popups[1].phase = 0;
}

/* --- the key ---------------------------------------------------------------*/

/* Dan brings a part of the key to its place. */
static void place_part(void)
{
    uint8_t *c, n;

    if (game.room != ROOM_KEY || dan.x >= 5 || !game.carries)
        return;
    game.carries = 0;
    ++game.parts;
    rules_say(9);
    rules_score(0x3000);
    if (game.parts != 5) {
        rules_say(11);
        return;
    }
    rules_say(1);
    rules_say(0x16);
    game.hours = 0;
    game.minutes = 0x11;
    game.seconds = 0;
    for (c = flags + 0x140, n = 6; n; --n, c += 32) {
        c[0] &= (uint8_t)~SOLID;
        c[1] &= (uint8_t)~SOLID;
        c[2] &= (uint8_t)~SOLID;
    }
}

/* --- a game ----------------------------------------------------------------*/

/* What was shot or taken is there again: the even objects, and the guns are solid. */
static void restore_rooms(void)
{
    uint8_t n = 0, k;
    uint16_t at, size;

    do {
        at = room_at[n];
        size = ORIG(at) | (uint16_t)ORIG(at + 1) << 8;
        for (at += 2; size; size -= 3, at += 3) {
            k = ORIG(at) - 0xC8;
            if (k >= 14)
                continue;
            ORIG(at) &= 0xFE;
            if (k < 8)
                ORIG(at + 2) |= 0x80;
            else
                ORIG(at + 2) &= 0x7F;
        }
    } while (++n);
}

void rules_game(void)
{
    uint16_t seed = game.seed;
    uint8_t frame = game.frame, passes = game.passes;

    memset(&game, 0, sizeof game);
    game.seed = seed;
    game.frame = frame;
    game.passes = passes;
    memset(&dan, 0, sizeof dan);
    memset(&treen, 0, sizeof treen);
    memset(&second, 0, sizeof second);
    memset(&left_treen, 0, sizeof left_treen);
    memset(&left_second, 0, sizeof left_second);
    memset(shots, 0, sizeof shots);
    memset(mines, 0, sizeof mines);
    rules_popups_off();
    memset(game.queue, 0xFF, 8);
    game.face_text = 0xFF;
    game.change = 0x80;
    game.ammo = 64;
    game.energy = 0;
    game.next = ROOM_FIRST;
    game.hours = 2;
    dan.y = 0x7B;
    dan.x = 3;
    dan.walk = DAN_WALKS;
    dan.look = FACT(DAN_WALKS);
    all_live();
    restore_rooms();
}

static void swap(body_t *a, body_t *b)
{
    body_t t;

    memcpy(&t, a, sizeof t);
    memcpy(a, b, sizeof t);
    memcpy(b, &t, sizeof t);
}

uint8_t rules_enter(void)
{
    const uint8_t *d = game.doors;
    uint8_t n;

    game_phase = 1;
    if (game.next == ROOM_OUT)
        return EV_OVER;
    swap(&treen, &left_treen);
    swap(&second, &left_second);
    n = game.before;
    game.before = game.room;
    game.room = game.next;
    if (game.next != n)
        treen.state = second.state = treen.left = second.left = 0;
    /* A Treen that was beside Dan in the lift comes after him. */
    if ((uint8_t)(left_treen.x - dan.x + 2) < 5 && left_treen.state == S_LIFT && dan.state == S_LIFT
        && left_treen.want & dan.want & (C_UP | C_DOWN)) {
        memcpy(&treen, &left_treen, sizeof treen);
        left_treen.state = left_treen.left = treen.left = 0;
        treen.state = S_FOLLOW;
        treen.was = S_LIFT;
        treen.jump = treen.want & C_UP ? treen.y - HEIGHT(treen.look) : 0x93 - treen.y;
        treen.y = dan.y;
    }
    game.lift = 0;
    if (game.room == ROOM_LAST)
        all_live();
    for (n = 0; n != SHOTS; ++n)
        shots[n].way = 0;
    for (n = 0; n != MINES; ++n)
        mines[n].kind = 0;
    rules_popups_off();
    memset(tiles, 0, 768);
    memset(flags, 0, 768);
    find_level();
    memset(things, 0xFF, sizeof things);
    things_n = 0;
    dirty_n = 0;
    build(game.room);
    rules_object(0, 0);
    for (n = 0; n != 6; ++n) {      /* the box of the planet, on the panel, begins here */
        tiles[0x27A + n] = FACT(0xC2E7 + n);
        flags[0x27A + n] = FRONT | SOLID | FONT;
    }
    if (game.room == 0x30)
        tip(0);
    if (game.room == 0xD2)
        tip(3);
    if (game.room == ROOM_LAST) {
        rules_say(0x17);
        game.face_text = 0x18;
    }
    if (game.room == ROOM_KEY)
        tip(5);
    fronts(0, 24, 32);
    doors();
    if (game.level != '4' && !second.state && !treen.state) {
        /* A door on the left at the height of one on the right */
        if (d[0] != 0xFF && (d[0] == d[4] || d[0] == d[6]))
            n = d[0];
        else if (d[2] != 0xFF && (d[2] == d[4] || d[2] == d[6]))
            n = d[2];
        else
            n = 0;
        if (n) {
            treen.y = n - 5;
            treen.x = (rules_random() & 15) + 8;
            if (treen_lives()) {
                treen.state = S_WALK;
                me = &treen;
                mine_looks = TREEN_LOOKS;
                treen_looks(rules_rnd());
            }
        }
    }
    if (game.room == 0x4E)
        rules_say(2);
    game.caught = 0;
    return EV_NONE;
}

uint8_t rules_caught(void)
{
    uint16_t at;

    rules_popups_off();
    if (game.over)
        return EV_OVER;
    if (game.ammo < 32)
        game.ammo = 32;
    game.change = 0x80;
    at = JAILS + 4 * (uint8_t)(game.level - '1');
    dan.state = S_NONE;
    dan.left = FACT(at) & 0x40;
    game.next = FACT(at + 1);
    dan.y = FACT(at + 2);
    dan.x = FACT(at + 3);
    dan.look = FACT(dan.walk + (dan.step & 7));
    return EV_NONE;
}

uint8_t rules_ending(void)
{
    if (game.parts != 5)
        return 0x19;
    return game.hours | game.minutes | game.seconds ? 0x1B : 0x1A;
}

static uint8_t leave(void)
{
    uint8_t r = game.room;

    switch (dan.leaves & 3) {
    case 0:
        game.next = r - 1;
        dan.x = 32 - WIDTH(dan.look);
        break;
    case 1:
        game.next = r + 1;
        dan.x = 0;
        break;
    case 2:
        game.next = r - 32;
        dan.y = 0x97;
        break;
    default:
        game.next = r + 32;
        dan.y = HEIGHT(dan.look) | 3;
    }
    return EV_ROOM;
}

uint8_t rules_step(void)
{
    switch (game_phase) {
    case 0:
        game_phase = 1;
        do_second();
        dan.can = FACT(STATES + dan.state);
        if (!(dan.can & CAN_HURT)) {
            if (game.over)
                return EV_OVER;
            if (game.caught) {
                rules_popups_off();
                rules_say(game.caught & 0x7F);
                return EV_CAUGHT;
            }
        }
        /* fall through */
    case 1:
        game_phase = 2;
        ++game.passes;
        if (game.keys & 31 || dan.can & CAN_STAND)
            game.idle = 0;
        else if (game.idle != 99)
            ++game.idle;
        if (!(game.passes & 3))
            game.blink ^= 0x80;
        energy();
        move_shots();
        face();
        guns_fire();
        move_mines();
        place_part();
        move_dan();
        break;
    case 2:
        game_phase = 3;
        if ((dan.leaves & 0xFC) == 4)
            return leave();
        move_shots();
        energy();
        break;
    default:
        game_phase = 0;
        if (game.level == '4')
            do_robot(&treen);
        else
            do_treen(&treen);
        rules_popups();
        move_shots();
    }
    return EV_NONE;
}
