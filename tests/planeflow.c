/*
 * planeflow.c - Phase 11 wave-flow harness (throwaway).
 *
 * Uses the flowtest include-main pattern to drive the REAL game flow:
 * title -> game start -> wave 1 -> forced wave end -> wave 2.  Then it
 * verifies the extended wave-end gate: with a flyer-dropped MIRV still
 * unresolved (g_wavePlaneSpawned = 1), Check.Wave.End must NOT end the
 * wave; once that MIRV resolves, it must.
 *
 * Rows:
 *   W1=<wave>   after the first forced wave end (should be 2)
 *   H=<0/1>     held: wave 2 did NOT end while the MIRV was pending
 *   W2=<wave>   after the MIRV resolves: wave ended, now 3
 *   DONE
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"
#include "input.h"
#include "render.h"
#include "scenery.h"
#include "ui.h"

/* Pull in the real game flow (statics included); main is renamed. */
#define main game_main_unused
#include "../src/main.c"
#undef main

int main(void)
{
    uint8_t w1;
    uint8_t held;
    uint8_t held2;
    uint8_t w2;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    highscore_load();
    g_highscore = 0;

    render_load_bank();
    render_init_sprites();

    ui_show_title();                /* returns on the injected Z */
    if (g_quit) {
        return 0;
    }
    game_start();                   /* wave 1: intro -> playfield */

    /* Force the wave-1 end: two enemies, both resolved. */
    g_waveToSpawn = 2;
    g_smartToSpawn = 0;
    g_waveSpawned = 2;
    g_waveResolved = 2;
    g_waveSplitSpawned = 0;
    game_check_wave_end();          /* -> End.Wave -> bonus -> wave 2 */
    w1 = g_wave;

    /* Park any flyer the wave-2 schedule created (the harness never
     * runs update_flyers, so a pending delay would block the gate
     * forever). */
    g_flyers[FLYER_JET].alive = 0;
    g_flyers[FLYER_JET].delay = 0;
    g_flyers[FLYER_SAUCER].alive = 0;
    g_flyers[FLYER_SAUCER].delay = 0;

    /* Wave 2 with a flyer MIRV in the air: the gate must hold. */
    g_waveToSpawn = 2;
    g_smartToSpawn = 0;
    g_waveSpawned = 2;
    g_waveResolved = 2;
    g_waveSplitSpawned = 0;
    g_wavePlaneSpawned = 1;
    game_check_wave_end();
    held = (uint8_t)(g_wave == 2);

    /* The MIRV resolves, but a flyer is still crossing: the wave must
     * STILL not end (the flyer itself blocks). */
    g_waveResolved = 3;
    g_flyers[FLYER_JET].alive = 1;
    game_check_wave_end();
    held2 = (uint8_t)(g_wave == 2);

    /* The flyer leaves the screen: now the wave ends. */
    g_flyers[FLYER_JET].alive = 0;
    game_check_wave_end();
    w2 = g_wave;

    /* Results go to storage (screen transitions wipe the console, and
     * every wave transition redraws the screen). */
    {
        FILE *f = fopen("PRESULT.TXT", "w");
        if (f != NULL) {
            fprintf(f, "W1=%u H=%u H2=%u W2=%u DONE\n",
                    (unsigned)w1, (unsigned)held, (unsigned)held2,
                    (unsigned)w2);
            fclose(f);
        }
    }
    neoSetCursor(0, 4);
    printf("W1=%u H=%u H2=%u W2=%u", (unsigned)w1, (unsigned)held,
           (unsigned)held2, (unsigned)w2);
    neoSetCursor(0, 5);
    printf("DONE");

    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
