/*
 * targettest.c - Phase 14 target-selection harness (throwaway).
 *
 * Verifies entities_pick_target (the arcade SetIcbmTarget port) through
 * seeded game state.  Each scenario runs 200 picks over a deterministic
 * rand() sequence; the row value is 0 when every pick was correct.
 *
 * Rows (0 = pass):
 *   A   all six cities alive, nothing targeted, 0 destroyed:
 *       picks only cities 0-5 and every city appears
 *   B   only city 3 alive: every pick is 3
 *   C   all cities dead: every pick is 6 (the base)
 *   D   cap reached (2 destroyed + city 3 targeted by an in-flight
 *       missile): every pick is 6 (the base takes over)
 *   E   cap reached and the base also targeted: every pick doubles up
 *       on the already-targeted city 3
 *   F   no cap, city 3 targeted and the base targeted: every pick
 *       doubles up on city 3 (alive), never the base
 *   G   wave-1 vertical spawn: vy is the arcade-scaled table speed (112)
 *   H   wave-15 spawn: vy is the capped table speed (651)
 *   I   full-speed rule: with no ammo/ABMs/explosions, one
 *       entities_update_enemies pass re-aims the in-flight enemy to 651
 *   DONE
 */

#include <stdio.h>
#include <stdlib.h>

#include "game.h"
#include "entities.h"

#define PICKS 200

static void clear_state(void)
{
    uint8_t i;

    for (i = 0; i < MAX_ENEMIES; ++i) {
        g_enemies[i].alive = 0;
    }
    g_enemyN = 0;
    for (i = 0; i < CITY_COUNT; ++i) {
        g_cityAlive[i] = 1;
    }
    g_citiesDestroyedWave = 0;
    g_fullSpeed = 0;
    g_sim.parity = 0;
    g_sim.turn = 0;
    g_sim.clock = 0;
    g_nextSpawn = 0x7FFFFFFFu;
}

static uint8_t run(uint8_t want, uint8_t allow)
{
    uint8_t k;
    uint8_t t;
    uint8_t bad = 0;

    for (k = 0; k < PICKS; ++k) {
        t = entities_pick_target();
        if (t != want && t != allow) {
            bad += 1;
        }
    }
    return bad;
}

int main(void)
{
    uint8_t verdict;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    srand(7);

    /* A: all alive, nothing targeted, 0 destroyed -> cities only. */
    clear_state();
    {
        uint8_t seen = 0;
        uint8_t k;
        uint8_t t;
        uint8_t anyBase = 0;

        for (k = 0; k < PICKS; ++k) {
            t = entities_pick_target();
            if (t >= CITY_COUNT) {
                anyBase = 1;
            } else {
                seen = (uint8_t)(seen | (1u << t));
            }
        }
        verdict = (uint8_t)((anyBase == 0 && seen == 0x3F) ? 0 : 1);
        printf("A=%u\n", (unsigned)verdict);
    }

    /* B: only city 3 alive. */
    clear_state();
    g_cityAlive[0] = 0;
    g_cityAlive[1] = 0;
    g_cityAlive[2] = 0;
    g_cityAlive[4] = 0;
    g_cityAlive[5] = 0;
    printf("B=%u\n", (unsigned)run(3, 3));

    /* C: all cities dead -> the base. */
    clear_state();
    for (verdict = 0; verdict < CITY_COUNT; ++verdict) {
        g_cityAlive[verdict] = 0;
    }
    printf("C=%u\n", (unsigned)run(CITY_COUNT, CITY_COUNT));

    /* D: cap reached (2 destroyed) + city 3 targeted -> the base. */
    clear_state();
    g_citiesDestroyedWave = 2;
    g_enemies[0].alive = 1;
    g_enemies[0].target = 3;
    g_enemyN = 1;
    printf("D=%u\n", (unsigned)run(CITY_COUNT, CITY_COUNT));

    /* E: cap reached and the base also targeted -> double up on the
     * already-targeted city 3. */
    clear_state();
    g_citiesDestroyedWave = 2;
    g_enemies[0].alive = 1;
    g_enemies[0].target = 3;
    g_enemies[1].alive = 1;
    g_enemies[1].target = CITY_COUNT;
    g_enemyN = 2;
    printf("E=%u\n", (unsigned)run(3, 3));

    /* F: no cap, only city 3 alive, city 3 targeted and the base
     * targeted -> double up on the alive city (never the base). */
    clear_state();
    g_cityAlive[0] = 0;
    g_cityAlive[1] = 0;
    g_cityAlive[2] = 0;
    g_cityAlive[4] = 0;
    g_cityAlive[5] = 0;
    g_enemies[0].alive = 1;
    g_enemies[0].target = 3;
    g_enemies[1].alive = 1;
    g_enemies[1].target = CITY_COUNT;
    g_enemyN = 2;
    printf("F=%u\n", (unsigned)run(3, 3));

    /* G: wave-1 vertical spawn - the arcade table's first entry. */
    clear_state();
    g_wave = 1;
    entities_spawn_enemy_at(0, 0, 2, g_cityX[2], g_cityX[2], 60);
    g_enemyN = 1;
    printf("G=%d,%d\n", (int)g_enemies[0].vx, (int)g_enemies[0].vy);

    /* H: wave 15+ - the capped table speed. */
    clear_state();
    g_wave = 20;
    entities_spawn_enemy_at(0, 0, 2, g_cityX[2], g_cityX[2], 60);
    g_enemyN = 1;
    printf("H=%d,%d\n", (int)g_enemies[0].vx, (int)g_enemies[0].vy);

    /* I: the full-speed rule - with no unfired ABMs, no in-flight ABMs
     * and no explosions, one real update pass re-aims the in-flight
     * enemy at the full rate. */
    clear_state();
    g_wave = 1;
    entities_spawn_enemy_at(0, 0, 2, g_cityX[2], g_cityX[2], 60);
    g_enemyN = 1;
    g_sim.end = 0x7FFFFFFFu;
    entities_update_enemies();
    printf("I=%d,%d\n", (int)g_enemies[0].vx, (int)g_enemies[0].vy);

    printf("DONE");

    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
