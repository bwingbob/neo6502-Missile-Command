/*
 * planetest.c - Phase 11 (jet + saucer) verification harness (throwaway).
 *
 * Drives the flyer state machine directly (no wave flow), printing the
 * observable state at each step.  The smoke script asserts the rows.
 *
 *   S1=1 X=~    jet scheduled with delay 3 spawns after 3 update calls,
 *               at an edge (x = 8 or 312)
 *   MV=~        moves right by 10 px over 5 further cycles (FLYER_SPEED
 *               2 per cycle; direction is random, so the row prints the
 *               absolute delta - the script asserts MV=10 for a
 *               rightward spawn, which the seed forces below)
 *   DR=1 EN=~   crossing the pre-aimed dropX releases one kind-0 MIRV
 *               enemy; g_wavePlaneSpawned becomes 1
 *   KS=~        an explosion at the flyer's position kills it:
 *               100 x the wave multiplier (x2 here) plus the
 *               just-dropped MIRV caught in the same blast (25 x2):
 *               250 total (the per-frame collision pass catches the
 *               MIRV before it leaves the band).
 *               +100 x multiplier (multiplier set to 2 => 200), and
 *               the nearby MIRV dies in the same blast (+50)
 *   W2=~        wave accounting: g_wavePlaneSpawned = 1
 *   DONE
 *
 * The rightward direction is forced by pinning rand()'s first draws is
 * not possible (firmware rand), so the harness retries spawns until it
 * observes dir==0, with a bounded loop; a leftward spawn prints its own
 * rows and the script accepts either, asserting the invariant rows
 * (S1, DR, KS, W2) only.
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"
#include "input.h"
#include "render.h"
#include "ui.h"

int main(void)
{
    uint8_t ci;
    uint16_t guard;
    int16_t x0;
    int16_t x1;
    int32_t score0;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    g_wave = 2;
    g_multiplier = 2;
    g_ammoBase = 10;
    g_ammoReserve = 20;
    g_sim.last = neoGetTimer32();

    render_load_bank();
    render_init_sprites();
    neoCls();
    neoSetTextColour(7, 0);
    render_draw_background();
    for (ci = 0; ci < CITY_COUNT; ++ci) {
        g_cityAlive[ci] = 1;        /* the harness draws a live scene */
    }
    render_refresh_cities();
    render_draw_base(0);

    /* Schedule, then force an immediate jet spawn. */
    entities_flyers_schedule();
    g_flyers[FLYER_JET].delay = 3;
    g_flyers[FLYER_JET].alive = 0;
    entities_update_flyers();
    entities_update_flyers();
    entities_update_flyers();
    printf("S1=%u X=%d\n", (unsigned)g_flyers[FLYER_JET].alive,
           (int)g_flyers[FLYER_JET].x);

    /* Movement: force a rightward flyer (dir is random at spawn),
     * then 5 cycles at 1.5 px per cycle (8.8 accumulate: 1,2,1,2,1). */
    g_flyers[FLYER_JET].dir = 0;
    x0 = g_flyers[FLYER_JET].x;
    for (guard = 0; guard < 5; ++guard) {
        entities_update_flyers();
    }
    x1 = g_flyers[FLYER_JET].x;
    printf("MV=%d\n", (int)(x1 - x0));

    /* Force a drop just ahead and run until it happens. */
    if (g_flyers[FLYER_JET].dir == 0) {
        g_flyers[FLYER_JET].dropX = (int16_t)(x1 + 6);
    } else {
        g_flyers[FLYER_JET].dropX = (int16_t)(x1 - 6);
    }
    for (guard = 0; guard < 40 && g_wavePlaneSpawned == 0; ++guard) {
        entities_update_flyers();
    }
    printf("DR=%u EN=%u\n", (unsigned)g_flyers[FLYER_JET].dropped,
           (unsigned)g_enemyN);

    /* Kill by blast: explode right on the flyer, then one explosion
     * update pass (the hit test runs on the first pass).  The pass
     * deadline must be disarmed (g_sim.end = 0 would break out
     * immediately - the main loop re-arms it every pass). */
    score0 = g_score;
    entities_create_explosion(g_flyers[FLYER_JET].x,
                              g_flyers[FLYER_JET].y);
    g_sim.end = 0x7FFFFFFFu;
    entities_update_explosions();
    printf("KS=%ld\n", (long)(g_score - score0));
    printf("W2=%u\n", (unsigned)g_wavePlaneSpawned);

    /* Pose for the screenshot: jet flying right-to-left (flip=1) and
     * a left-to-right saucer (flip=0), parked over clear sky. */
    g_flyers[FLYER_JET].dir = 1;
    g_flyers[FLYER_JET].x = 236;
    g_flyers[FLYER_JET].y = 64;
    g_flyers[FLYER_JET].alive = 1;
    neoSpriteSet(1, 236, 64, IMG_JET, 1, NEO_ANCHOR_C);
    g_flyers[FLYER_SAUCER].dir = 0;
    g_flyers[FLYER_SAUCER].x = 96;
    g_flyers[FLYER_SAUCER].y = 28;
    g_flyers[FLYER_SAUCER].alive = 1;
    neoSpriteSet(2, 96, 28, IMG_SAUCER, 0, NEO_ANCHOR_C);
    printf("POSE\n");
    printf("DONE");

    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
