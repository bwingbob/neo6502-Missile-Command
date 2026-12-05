/*
 * costprobe.c - blast-update cost + deadline clipping probe.
 *
 * Part A: time 24 real blast updates (erase+paint, radius cycling the
 * sequence) with the deadline disabled - cs per update.
 * Part B: run 100 frames with the game's real pass budget (end = now+2)
 * over 20 alive blasts, count updates per frame and the rotation length
 * (frames between successive updates of slot 0).
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"
#include "render.h"

int main(void)
{
    uint32_t t0;
    uint32_t t1;
    uint32_t f;
    uint16_t upd;
    uint16_t frames;
    uint16_t rot;
    uint8_t lastAge;
    uint32_t lastClock;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    g_sim.last = neoGetTimer32();
    g_sim.end = 0x7FFFFFFFu;

    /* Part A: cost of one real blast update (radius changed each time). */
    g_explosions[0].x = 160;
    g_explosions[0].y = 120;
    g_explosions[0].alive = 1;
    g_explosions[0].age = 0;
    g_explosions[0].radius = 0;
    t0 = neoGetTimer32();
    for (f = 1; f <= 24; ++f) {
        g_explosions[0].age = (uint8_t)f;
        entities_update_explosions();   /* slot 0 only alive */
        g_explosions[0].alive = 1;      /* keep it coming */
        g_explosions[0].age = (uint8_t)f;
        g_explosions[0].lastTick = (int16_t)g_sim.clock;
    }
    t1 = neoGetTimer32();
    printf("A_CS=%lu\n", (unsigned long)(t1 - t0));

    /* Part B: 20 alive blasts, real budget. */
    for (f = 0; f < EXP_SLOTS; ++f) {
        g_explosions[f].alive = 1;
        g_explosions[f].x = (int16_t)(20 + f * 15);
        g_explosions[f].y = 100;
        g_explosions[f].age = 0;
        g_explosions[f].radius = 0;
        g_explosions[f].lastTick = (int16_t)g_sim.clock;
    }
    upd = 0;
    frames = 0;
    rot = 0;
    lastAge = 0;
    lastClock = 0;
    g_redrawDefer = 1;              /* the main loop defers redraws; the
                                     * drain runs outside the pass and
                                     * does not affect the rotation, so
                                     * the pending flag is left set here */
    for (f = 0; f < 200; ++f) {
        uint8_t a0 = g_explosions[0].age;

        g_sim.clock += 2;
        g_sim.end = neoGetTimer32() + 2;
        entities_update_explosions();
        upd += (uint16_t)(g_explosions[0].age - a0 != 0 ? 1 : 0);
        if (g_explosions[0].age != lastAge) {
            if (lastAge != 0) {
                rot = (uint16_t)(g_sim.clock - lastClock);
            }
            lastAge = g_explosions[0].age;
            lastClock = g_sim.clock;
        }
        frames += 1;
    }
    printf("B_UPD=%lu\n", (unsigned long)upd);
    printf("B_ROT=%lu\n", (unsigned long)rot);
    printf("DONE");

    while (neoReadChar() == 0) {
        /* stay resident for the smoke script */
    }
    return 0;
}
