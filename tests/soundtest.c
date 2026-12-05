/*
 * soundtest.c - Phase 8s (sound) verification harness (throwaway).
 *
 * Exercises every new sound call and prints the firmware channel note
 * counts (group 8 function 6).  The deterministic cases are asserted
 * by the smoke script; the built-in effects' note counts are generated
 * data (not in the source tree), so those rows are reported as
 * observed runtime evidence of the call paths working.
 *
 * Rows:
 *   J=3     three queued jingle notes on a reset channel
 *   L=1     ABM launch: one queued tone on channel 1
 *   F=1     enemy fall whistle queued on channel 0
 *   X=1,3   first rumble on channel 2; channel 3 still holds the
 *           jingle's 3 notes (PlaySound/QueueSound append, they do
 *           not clear - verified)
 *   I=1     impact: the built-in EXPL_LONG is a single-note effect
 *           (verified on a reset channel)
 *   R=0     all channels silent after sounds_reset()
 *   T=2     fire fails with no ammo: two tweet notes queued on ch 1
 *   Q=2     fire fails with all 8 ABM slots busy: two tweet notes
 *   B20=2   arcade budget (total ordnance 21 >= 20) refuses: tweets
 *   B16=2   arcade ABM budget (8 in-flight + 8 exploding ABMs = 16)
 *           refuses: tweets
 *   BOK=1   budget clear again: the press launches (whoosh)
 *   DONE
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"
#include "input.h"
#include "render.h"
#include "sounds.h"
#include "ui.h"

int main(void)
{
    uint8_t i;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    g_enemyN = 1;                   /* let the fire guard through */
    g_ammoBase = 10;
    g_sim.last = neoGetTimer32();

    /* Jingle on a fresh channel 3: exactly three queued notes. */
    sounds_reset();
    sfx_wave_start();
    printf("J=%u\n", (unsigned)neoSoundStatus(3));

    /* ABM launch: fire through the real path. */
    g_aim.x = 160;
    g_aim.y = 110;
    entities_fire_abm();
    printf("L=%u E%u\n", (unsigned)neoSoundStatus(1), (unsigned)NEO_ERR);
    /* Enemy fall whistle. */
    sfx_enemy_fall(400);
    printf("F=%u E%u\n", (unsigned)neoSoundStatus(0), (unsigned)NEO_ERR);

    /* Detonation (first rumble on channel 2). */
    sfx_detonation();
    printf("X=%u,%u E%u\n", (unsigned)neoSoundStatus(2),
           (unsigned)neoSoundStatus(3), (unsigned)NEO_ERR);

    /* Impact (channel 3, after a reset so the count is
     * deterministic - the jingle's notes decay while we print). */
    neoResetChannel(3);
    sfx_impact();
    printf("I=%u E%u\n", (unsigned)neoSoundStatus(3), (unsigned)NEO_ERR);

    /* Reset: everything silent. */
    sounds_reset();
    printf("R=%u\n", (unsigned)neoSoundStatus(0));

    /* Fire failure, out of ammo: two tweet notes appended on ch 1. */
    g_ammoBase = 0;
    g_ammoReserve = 0;
    entities_fire_abm();
    printf("T=%u E%u\n", (unsigned)neoSoundStatus(1), (unsigned)NEO_ERR);

    /* Fire failure, all 8 ABM slots busy: two tweet notes again. */
    sounds_reset();
    g_ammoBase = 10;
    g_abmActive = ABM_SLOTS;
    for (i = 0; i < ABM_SLOTS; ++i) {
        g_abms[i].alive = 1;
    }
    entities_fire_abm();
    printf("Q=%u E%u\n", (unsigned)neoSoundStatus(1), (unsigned)NEO_ERR);

    /* Arcade fire budget, with the .bsc guard switched off so the new
     * gate is what refuses the press.  B20: 8 in-flight ABMs + 8 live
     * enemies + 5 exploding ICBMs = 21 >= 20 -> refused, tweet. */
    g_abmOverloadEnabled = 0;
    sounds_reset();
    g_ammoBase = 10;
    g_abmActive = ABM_SLOTS;
    for (i = 0; i < ABM_SLOTS; ++i) {
        g_abms[i].alive = 1;
    }
    g_enemyN = 8;
    for (i = 0; i < 5; ++i) {
        entities_create_explosion((int16_t)(30 + i * 50), 100);
    }
    entities_fire_abm();
    printf("B20=%u E%u\n", (unsigned)neoSoundStatus(1), (unsigned)NEO_ERR);

    /* B16: ABM budget 8 in-flight + 8 exploding ABMs = 16 -> refused. */
    sounds_reset();
    for (i = 0; i < ABM_SLOTS; ++i) {
        entities_create_explosion((int16_t)(30 + i * 38), 60);
        g_explosions[g_expNew].hadTarget = 1;
    }
    entities_fire_abm();
    printf("B16=%u E%u\n", (unsigned)neoSoundStatus(1), (unsigned)NEO_ERR);

    /* Budget clear again: the same press launches (whoosh = 1 note). */
    sounds_reset();
    g_abmActive = 0;
    g_enemyN = 1;
    for (i = 0; i < ABM_SLOTS; ++i) {
        g_abms[i].alive = 0;
    }
    for (i = 0; i < EXP_SLOTS; ++i) {
        g_explosions[i].alive = 0;
    }
    entities_fire_abm();
    printf("BOK=%u E%u\n", (unsigned)neoSoundStatus(1), (unsigned)NEO_ERR);

    g_abmOverloadEnabled = 1;
    sounds_reset();

    /* Fire gate with no missiles in flight: a live saucer keeps the
     * press alive (BF: the launch whoosh = 1 note), an empty sky
     * refuses it (BNF: the tweet-tweet = 2 notes).  The no-enemy
     * guard must not lock the player out of shooting the flyers. */
    g_ammoBase = 10;
    g_abmActive = 0;
    for (i = 0; i < ABM_SLOTS; ++i) {
        g_abms[i].alive = 0;
    }
    g_enemyN = 0;
    g_flyers[0].alive = 0;
    g_flyers[1].alive = 1;
    entities_fire_abm();
    printf("BF=%u E%u\n", (unsigned)neoSoundStatus(1), (unsigned)NEO_ERR);

    sounds_reset();
    g_ammoBase = 10;
    g_flyers[1].alive = 0;
    entities_fire_abm();
    printf("BNF=%u E%u\n", (unsigned)neoSoundStatus(1), (unsigned)NEO_ERR);

    /* Smart bombs only: they spawn into the shared enemy slots and are
     * counted by g_enemyN, so the gate must let the press through.
     * BSB spawns a kind-2 smart bomb through the real path (which
     * increments the count) and expects the launch whoosh. */
    sounds_reset();
    g_ammoBase = 10;
    entities_spawn_enemy_at(0, 2, 6, 160, 100, -6);
    entities_fire_abm();
    printf("BSB=%u N%u E%u\n", (unsigned)neoSoundStatus(1),
           (unsigned)g_enemyN, (unsigned)NEO_ERR);

    sounds_reset();
    printf("DONE");

    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
