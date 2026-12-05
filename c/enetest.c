/*
 * enetest.c - Phase 5c parity harness (throwaway, like abmtest.c).
 *
 * Seeds 4 enemies through the real entities_spawn_enemy_at(), drives
 * entities_update_explosions() + entities_update_enemies() with the main
 * loop's rotation, and scripts two explosions: one on the smart enemy's
 * path (forces a dodge and later a wall bounce) and one on a normal
 * enemy's path (forces a kill -> score -> chain explosion).  The wave is
 * 2+ so the MIRV split fires naturally; impacts destroy a city and hit
 * the base.  Rand spawning is disabled via g_nextSpawn.
 *
 * All text printed after the run.  Compared line by line against the
 * .bsc oracle (eneref.bsc).
 *
 * Layout (53x30 console):
 *   rows 0-3   S<i> <x>,<y> <vx>,<vy>     seeds (wave-12 speed 819)
 *   rows 4-15  C<f> <i>:x,y,vn,a ...      f = 16,32,48,64,80,96 (2 rows)
 *   row  16    B <f>:<slots>              births (splits)
 *   row  17    D <f>:<slots>              deaths (kills + impacts)
 *   row  18    F s=.. c=.. am=../.. bt=.. ms=.. go=..
 *   row  19    DONE
 */

#include <stdio.h>
#include <string.h>

#include "game.h"
#include "entities.h"
#include "render.h"

struct Seed {
    uint8_t kind;
    uint8_t target;
    int16_t tx;
    int16_t x;
};

static const struct Seed seeds[4] = {
    { 0, 1, 75, 100 },          /* normal, city 1      */
    { 0, 6, 160, 160 },         /* normal, base        */
    { 2, 3, 205, 60 },          /* smart, city 3       */
    { 0, 4, 245, 8 }            /* normal, city 4      */
};

static char lines[21][54];
static char births[40];
static char deaths[40];

int main(void)
{
    uint8_t i;
    uint32_t f;
    static const uint32_t checkpoints[3] = { 16, 32, 48 };
    static const char *cityNames = "012345";

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    g_wave = 12;                    /* speed capped at 819 */
    g_multiplier = 2;
    g_ammoBase = 10;
    g_ammoReserve = 20;
    g_nextBonusAt = 10000;
    for (i = 0; i < 6; ++i) {
        g_cityAlive[i] = 1;         /* Start.Wave does this in the game   */
    }
    g_waveToSpawn = 0;              /* no rand spawns; seeds only */
    g_smartToSpawn = 0;
    g_nextSpawn = 0x7FFFFFFFu;
    g_sim.last = neoGetTimer32();

    render_load_bank();
    render_init_sprites();          /* reset sprite slots before any
                                     * sprite API use (the smart head
                                     * rides slot 3+n) */

    for (i = 0; i < 4; ++i) {
        entities_spawn_enemy_at(i, seeds[i].kind, seeds[i].target,
                                seeds[i].tx, seeds[i].x, -6);
        sprintf(lines[i], "S%u %d,%d %d,%d", (unsigned)i,
                (int)g_enemies[i].x, (int)g_enemies[i].y,
                (int)g_enemies[i].vx, (int)g_enemies[i].vy);
    }

    for (f = 1; f <= 48; ++f) {
        uint8_t wasAlive[MAX_ENEMIES];
        if (f == 2) {
            entities_create_explosion(110, 40);   /* on the smart path */
        }
        if (f == 20) {
            entities_create_explosion(103, 79);   /* on e3's path      */
        }
        for (i = 0; i < MAX_ENEMIES; ++i) {
            wasAlive[i] = g_enemies[i].alive;
        }
        g_sim.parity ^= 1;
        g_sim.turn = (uint8_t)((g_sim.turn + 1) & 3);
        g_sim.turn5 = (uint8_t)((g_sim.turn5 + 1) % 5);
        g_sim.clock += 4;
        g_sim.end = 0x7FFFFFFFu;
        entities_update_explosions();
        entities_update_abms();
        entities_update_enemies();
        for (i = 0; i < MAX_ENEMIES; ++i) {
            char one[10];
            if (g_enemies[i].alive && wasAlive[i] == 0) {
                sprintf(one, " %u:%u", (unsigned)f, (unsigned)i);
                if (strlen(births) + strlen(one) < sizeof(births)) {
                    strcat(births, one);
                }
            }
            if (wasAlive[i] && g_enemies[i].alive == 0) {
                sprintf(one, " %u:%u", (unsigned)f, (unsigned)i);
                if (strlen(deaths) + strlen(one) < sizeof(deaths)) {
                    strcat(deaths, one);
                }
            }
        }
        for (i = 0; i < 3; ++i) {
            if (f == checkpoints[i]) {
                uint8_t r = (uint8_t)(4 + i * 2);
                sprintf(lines[r],
                        "C%ua 0:%d,%d,%u,%u %d,%d 1:%d,%d,%u,%u %d,%d",
                        (unsigned)f,
                        (int)g_enemies[0].x, (int)g_enemies[0].y,
                        (unsigned)g_enemies[0].vtxN,
                        (unsigned)g_enemies[0].alive,
                        (int)g_enemies[0].vx, (int)g_enemies[0].vy,
                        (int)g_enemies[1].x, (int)g_enemies[1].y,
                        (unsigned)g_enemies[1].vtxN,
                        (unsigned)g_enemies[1].alive,
                        (int)g_enemies[1].vx, (int)g_enemies[1].vy);
                sprintf(lines[r + 1],
                        "C%ub 2:%d,%d,%u,%u %d,%d 3:%d,%d,%u,%u %d,%d",
                        (unsigned)f,
                        (int)g_enemies[2].x, (int)g_enemies[2].y,
                        (unsigned)g_enemies[2].vtxN,
                        (unsigned)g_enemies[2].alive,
                        (int)g_enemies[2].vx, (int)g_enemies[2].vy,
                        (int)g_enemies[3].x, (int)g_enemies[3].y,
                        (unsigned)g_enemies[3].vtxN,
                        (unsigned)g_enemies[3].alive,
                        (int)g_enemies[3].vx, (int)g_enemies[3].vy);
            }
        }
    }
    sprintf(lines[16], "B%s", births);
    sprintf(lines[17], "D%s", deaths);
#ifdef MC_DEBUG
    sprintf(lines[18], "E%s", g_dbgEvents);
#else
    sprintf(lines[18], "E(no-dbg)");
#endif
    sprintf(lines[19],
            "F s=%ld c=%c%c%c%c%c%c am=%u/%u bt=%u ms=%u go=%u",
            (long)g_score,
            g_cityAlive[0] ? cityNames[0] : '-',
            g_cityAlive[1] ? cityNames[1] : '-',
            g_cityAlive[2] ? cityNames[2] : '-',
            g_cityAlive[3] ? cityNames[3] : '-',
            g_cityAlive[4] ? cityNames[4] : '-',
            g_cityAlive[5] ? cityNames[5] : '-',
            (unsigned)g_ammoBase, (unsigned)g_ammoReserve,
            (unsigned)g_baseHitTimer, (unsigned)g_waveMirvSplit,
            (unsigned)g_gameOver);
    sprintf(lines[20], "DONE");

    for (i = 0; i < 21; ++i) {
        if (lines[i][0] != '\0') {
            neoSetCursor(0, i);
            printf("%s", lines[i]);
        }
    }

    /* Leave the final e2/e3 state on the debug rows for post-mortem. */
    neoSetCursor(0, 25);
    printf("T %d,%d %d,%d", (int)g_enemies[2].x, (int)g_enemies[2].y,
           (int)g_enemies[2].vx, (int)g_enemies[2].vy);
    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
