/* The way into bank rules, and the random numbers. */
#include "rules/rules.h"
#include "game/machine.h"

/* In place of the refresh register that the original reads. */
static uint16_t mix = 0x2D35;

uint8_t rules_random(void)
{
    mix ^= mix << 7;
    mix ^= mix >> 9;
    mix ^= mix << 8;
    return (uint8_t)(mix >> 5) & 127;
}

void *rules_run(void *request)
{
    uint8_t r = 0;

    switch ((uint8_t)(uint16_t)request) {
    case R_INDEX:
        game.seed = 12345;
        rules_index();
        break;
    case R_GAME:
        rules_game();
        break;
    case R_ENTER:
        r = rules_enter();
        break;
    case R_STEP:
        mix += game.keys;           /* what the player does makes them different */
        if (!mix)
            mix = 1;
        r = rules_step();
        break;
    case R_TICK:
        rules_tick();
        break;
    case R_CLOCK:                   /* ten minutes */
        for (arg_w = 0x7530; arg_w; --arg_w)
            rules_clock();
        break;
    case R_CAUGHT:
        r = rules_caught();
        break;
    case R_ENDING:
        r = rules_ending();
        break;
    case R_POPUP:                   /* message arg_a in slot 0 at arg_w, colours arg_b */
        rules_popup(0, arg_a, arg_w, arg_b);
        break;
    case R_OFF:
        rules_popups_off();
        break;
    case R_STAGE:                   /* an empty stage with objects arg_a at arg_w, or a clean one when it is 0xFF */
        r = 0;
        if (arg_a == 0xFF) {
            uint16_t n;
            for (n = 0; n != 768; ++n)
                tiles[n] = flags[n] = 0;
        } else
            rules_object(arg_a, arg_w);
        break;
    }
    return (void *)(uint16_t)r;
}
