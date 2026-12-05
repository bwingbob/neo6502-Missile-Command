/*
 * planedrop.c - Phase 11 drop-reliability harness (throwaway).
 *
 * Drives the REAL game flow with an idle player (no ABMs fired):
 * title -> game start -> forced wave-1 end -> wave 2, then runs the
 * real per-frame update sequence (explosions, ABMs, enemies, flyers,
 * wave-end check) for up to 4500 frames or until wave 4 starts, so
 * several scheduled flyers live out their passes under genuine game
 * conditions.
 *
 * Every flyer lifecycle event is logged to storage/PDROP.LOG:
 *   SP <wave> <slot> x y dir dropX        flyer spawned
 *   DR <wave> <slot> x y ok=<0/1>         drop attempt (ok: enemy slot)
 *   EX <wave> <slot> x                    left the screen (no drop)
 *   KX <wave> <slot>                      killed by a blast
 *   WV <wave>                             wave transition
 *   END frames=<n> drops=<n> waves=<n>
 *
 * The host asserts: every flyer either drops (ok=1) or is killed
 * before its drop point; no flyer exits without dropping.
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

static FILE *logf;

static void log_spawn(uint8_t n)
{
    fprintf(logf, "SP %u %u %d %d %u %d\n", (unsigned)g_wave, (unsigned)n,
            (int)g_flyers[n].x, (int)g_flyers[n].y,
            (unsigned)g_flyers[n].dir, (int)g_flyers[n].dropX);
}

int main(void)
{
    uint32_t frame;
    uint32_t frames = 0;
    uint16_t drops = 0;
    uint8_t waves = 0;
    uint8_t lastWave;
    uint8_t wasAlive[FLYER_COUNT];
    uint8_t wasDropped[FLYER_COUNT];
    uint8_t i;

    logf = fopen("PDROP.LOG", "w");
    if (logf == NULL) {
        return 1;
    }

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    highscore_load();
    g_highscore = 0;

    render_load_bank();
    render_init_sprites();

    ui_show_title();                /* returns on the injected Z */
    if (g_quit) {
        fclose(logf);
        return 0;
    }
    game_start();                   /* wave 1 */

    /* Force the wave-1 end so the run starts at wave 2 (real
     * schedule). */
    g_waveToSpawn = 2;
    g_smartToSpawn = 0;
    g_waveSpawned = 2;
    g_waveResolved = 2;
    g_waveSplitSpawned = 0;
    g_wavePlaneSpawned = 0;
    game_check_wave_end();
    fprintf(logf, "WV %u\n", (unsigned)g_wave);
    waves = 1;
    lastWave = g_wave;

    for (i = 0; i < FLYER_COUNT; ++i) {
        wasAlive[i] = g_flyers[i].alive;
        wasDropped[i] = g_flyers[i].dropped;
    }

    for (frame = 0; frame < 4500; ++frame) {
        /* Advance the sim exactly like the real loop (idle player:
         * no fire, no movement, no mouse). */
        g_sim.parity ^= 1;
        g_sim.turn = (uint8_t)((g_sim.turn + 1) & 3);
        g_sim.turn5 = (uint8_t)((g_sim.turn5 + 1) % 5);
        g_sim.clock += 1;
        g_sim.end = 0x7FFFFFFFu;

        entities_update_explosions();
        entities_update_abms();
        entities_update_enemies();
        entities_update_flyers();
        game_check_wave_end();
        frames += 1;

        /* Flyer lifecycle events (state transitions only). */
        for (i = 0; i < FLYER_COUNT; ++i) {
            if (wasAlive[i] == 0 && g_flyers[i].alive) {
                log_spawn(i);
            }
            if (g_flyers[i].alive && wasDropped[i] == 0 &&
                g_flyers[i].dropped) {
                drops += 1;
                fprintf(logf, "DR %u %u %d %d ok=1\n", (unsigned)g_wave,
                        (unsigned)i, (int)g_flyers[i].x,
                        (int)g_flyers[i].y);
            }
            if (wasAlive[i] && g_flyers[i].alive == 0) {
                if (g_flyers[i].x > 328 || g_flyers[i].x < -8) {
                    fprintf(logf, "EX %u %u x=%d\n", (unsigned)g_wave,
                            (unsigned)i, (int)g_flyers[i].x);
                } else {
                    fprintf(logf, "KX %u %u x=%d dr=%u\n",
                            (unsigned)g_wave, (unsigned)i,
                            (int)g_flyers[i].x,
                            (unsigned)g_flyers[i].dropped);
                }
            }
            wasAlive[i] = g_flyers[i].alive;
            wasDropped[i] = g_flyers[i].dropped;
        }

        if (g_wave != lastWave) {
            fprintf(logf, "WV %u\n", (unsigned)g_wave);
            lastWave = g_wave;
            waves += 1;
            if (waves >= 3) {
                break;              /* saw wave 2 and wave 3 through */
            }
        }
    }

    fprintf(logf, "END frames=%lu drops=%u waves=%u\n",
            (unsigned long)frames, (unsigned)drops, (unsigned)waves);
    fclose(logf);

    neoSetCursor(0, 4);
    printf("F=%lu D=%u", (unsigned long)frames, (unsigned)drops);
    neoSetCursor(0, 5);
    printf("DONE");

    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
