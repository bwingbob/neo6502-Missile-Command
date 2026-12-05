/*
 * benchtest.c - Phase 9 burst benchmark (throwaway).
 *
 * Maintains the high-load configuration (8 enemies / 8 ABMs / 5
 * explosions, the .bsc density-profile load) and runs 64 measured
 * update+draw cycles back-to-back with no timer pacing and no vsync,
 * timed by the 100 Hz firmware timer.  The loaded frame cost is well
 * above the timer floor (the earlier empty-load profile read 0 cs
 * because a whole frame fit under the 10 ms resolution), so the timer
 * resolves it.  The frame counter (group 5 fn 37) proved unreliable in
 * this role and is not used.
 *
 * Rows (below the status band; trails may overwrite the LOAD row mid-
 * run, the final rows are printed after the loop):
 *   LOAD 8/8/<BENCH_EXP>  the maintained counts (BENCH_EXP: explosions,
 *                         default 5, the .bsc density-profile load)
 *   CYC=64 CS=<dt>      cycles and elapsed centiseconds
 *   CMS100=<dt*100/64>  cs per cycle, x100
 *   CK=<checksum>       state checksum so the work cannot be elided
 *   DONE
 */

#include <stdio.h>
#include <string.h>

#include "game.h"
#include "entities.h"
#include "input.h"
#include "render.h"
#include "ui.h"

#ifndef BENCH_EXP
#define BENCH_EXP 5
#endif

static const int16_t targets[8][2] = {
    { 40, 40 }, { 280, 40 }, { 40, 180 }, { 280, 180 },
    { 100, 60 }, { 220, 60 }, { 120, 30 }, { 200, 150 }
};

int main(void)
{
    uint8_t i;
    uint8_t j;
    uint32_t cycles;
    uint32_t t0;
    uint32_t dt;
    uint32_t checksum;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    g_fireGateOff = 1;              /* keep the fixed load: no arcade
                                     * 16/20 budget refusals here       */
    g_wave = 12;
    g_multiplier = 2;
    g_ammoBase = 10;
    g_ammoReserve = 20;
    g_highscore = 0;
    g_sim.last = neoGetTimer32();

    render_load_bank();
    render_init_sprites();
    neoCls();
    neoSetTextColour(7, 0);
    render_draw_background();
    for (i = 0; i < CITY_COUNT; ++i) {
        g_cityAlive[i] = 1;         /* the harness draws a live scene */
    }
    render_refresh_cities();
    render_draw_base(0);
    render_draw_status();

    /* Seed the load. */
    for (i = 0; i < MAX_ENEMIES; ++i) {
        entities_spawn_enemy_at(i, (uint8_t)(i % 3),
                                (uint8_t)(i % 6), targets[i][0],
                                (int16_t)(40 + i * 30), -6);
    }
    for (i = 0; i < ABM_SLOTS; ++i) {
        g_aim.x = targets[i][0];
        g_aim.y = targets[i][1];
        entities_fire_abm();
    }
    for (i = 0; i < BENCH_EXP; ++i) {
        entities_create_explosion((int16_t)(20 + (i % 8) * 38),
                                  (int16_t)(60 + (i / 8) * 40));
    }
    neoSetCursor(0, 8);
    printf("LOAD 8/8/%u", (unsigned)BENCH_EXP);

    /* One cycle = one full pass over explosions, ABMs and enemies plus
     * the draw.  Runs one simulation step (advancing the rotation and
     * clock exactly like the main loop). */
    for (i = 0; i < 8; ++i) {
        g_sim.parity ^= 1;
        g_sim.turn = (uint8_t)((g_sim.turn + 1) & 3);
        g_sim.turn5 = (uint8_t)((g_sim.turn5 + 1) % 5);
        g_sim.clock += 4;
        g_sim.end = 0x7FFFFFFFu;
        for (j = 0; j < BENCH_EXP; ++j) {
            /* Keep the load alive AND make the draw bands realistic:
             * cycle each blast's age through the radius sequence so
             * every update paints/erases real octagon rings (the
             * earlier age=0 hack left the bands empty and never
             * measured the explosion draw cost). */
            g_explosions[j].age = (uint8_t)(2 + (j + cycles) % 12);
        }
        entities_update_explosions();
        entities_update_abms();
        entities_update_enemies();
        render_frame();

        if (g_abmActive < ABM_SLOTS) {
            for (j = 0; j < ABM_SLOTS; ++j) {
                if (g_abms[j].alive == 0) {
                    g_aim.x = targets[j][0];
                    g_aim.y = targets[j][1];
                    entities_fire_abm();
                }
            }
        }
        if (g_enemyN < MAX_ENEMIES) {
            for (j = 0; j < MAX_ENEMIES; ++j) {
                if (g_enemies[j].alive == 0) {
                    entities_spawn_enemy_at(j, (uint8_t)(j % 3),
                                            (uint8_t)(j % 6),
                                            targets[j][0],
                                            (int16_t)(40 + j * 30), -6);
                    if (g_enemyN >= MAX_ENEMIES) {
                        break;
                    }
                }
            }
        }
    }

    /* Measured burst: 64 cycles. */
    cycles = 0;
    t0 = neoGetTimer32();
    for (i = 0; i < 64; ++i) {
        g_sim.parity ^= 1;
        g_sim.turn = (uint8_t)((g_sim.turn + 1) & 3);
        g_sim.turn5 = (uint8_t)((g_sim.turn5 + 1) % 5);
        g_sim.clock += 4;
        g_sim.end = 0x7FFFFFFFu;
        for (j = 0; j < BENCH_EXP; ++j) {
            g_explosions[j].age = (uint8_t)(2 + (j + i) % 12);
        }
        entities_update_explosions();
        entities_update_abms();
        entities_update_enemies();
        render_frame();

        if (g_abmActive < ABM_SLOTS) {
            for (j = 0; j < ABM_SLOTS; ++j) {
                if (g_abms[j].alive == 0) {
                    g_aim.x = targets[j][0];
                    g_aim.y = targets[j][1];
                    entities_fire_abm();
                }
            }
        }
        if (g_enemyN < MAX_ENEMIES) {
            for (j = 0; j < MAX_ENEMIES; ++j) {
                if (g_enemies[j].alive == 0) {
                    entities_spawn_enemy_at(j, (uint8_t)(j % 3),
                                            (uint8_t)(j % 6),
                                            targets[j][0],
                                            (int16_t)(40 + j * 30), -6);
                    if (g_enemyN >= MAX_ENEMIES) {
                        break;
                    }
                }
            }
        }
        cycles += 1;
    }
    dt = neoGetTimer32() - t0;

    checksum = 0;
    for (i = 0; i < MAX_ENEMIES; ++i) {
        checksum = checksum * 31u + (uint32_t)g_enemies[i].x +
                   (uint32_t)g_enemies[i].y;
    }
    for (i = 0; i < ABM_SLOTS; ++i) {
        checksum = checksum * 31u + (uint32_t)g_abms[i].x;
    }

    neoSetCursor(0, 9);
    printf("CYC=%lu CS=%lu", (unsigned long)cycles, (unsigned long)dt);
    neoSetCursor(0, 10);
    printf("CMS100=%lu", (unsigned long)(dt * 100u / cycles));
    neoSetCursor(0, 11);
    printf("CK=%lu", (unsigned long)checksum);
    neoSetCursor(0, 12);
    printf("DONE");

    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
