/*
 * abmtest.c - Phase 5a parity harness (throwaway, like wraptest.c).
 *
 * Seeds 8 ABMs at fixed targets through the real entities_fire_abm(),
 * drives entities_update_abms() with the same slot rotation the main loop
 * uses, and prints launch velocities, per-frame positions and arrivals.
 * All text is printed AFTER the run so the trail drawing cannot overwrite
 * it.  Output is compared line by line against the .bsc oracle
 * (abmref.bsc), which runs the same arithmetic through the BASIC
 * interpreter's own float/int()/backslash semantics.
 *
 * Layout (53x30 console, cursor positioned, no scrolling):
 *   rows 0-7   V<i> <vx> <vy>          launch velocities
 *   row   8    ACTIVE <n>              at launch
 *   rows 9-23  P/Q/N for f = 2,4,6,8,10
 *   row  24    A <frame>,<slot> ...    arrivals, accumulated
 *   row  26    DONE
 */

#include <stdio.h>
#include <string.h>

#include "game.h"
#include "entities.h"

static const int16_t targets[ABM_SLOTS][2] = {
    { 160, 30 }, { 40, 40 }, { 280, 40 }, { 40, 180 },
    { 280, 180 }, { 100, 60 }, { 220, 60 }, { 120, 30 }
};

static char lines[27][46];
static char arrivals[48];

int main(void)
{
    uint8_t i;
    uint32_t f;
    uint8_t launched = 0;
    static const uint32_t checkpoints[5] = { 2, 4, 6, 8, 10 };

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;             /* deterministic: no mouse input      */
    g_enemyN = 1;                   /* let the fire guard through         */
    g_fireGateOff = 1;              /* parity target is the .bsc, which
                                     * has no arcade 16/20 budget        */
    g_ammoBase = 10;                /* Start.Wave does this in the game   */
    g_sim.last = neoGetTimer32();

    for (i = 0; i < ABM_SLOTS; ++i) {
        g_aim.x = targets[i][0];
        g_aim.y = targets[i][1];
        entities_fire_abm();
        sprintf(lines[i], "V%u %d %d", (unsigned)i,
                (int)g_abms[i].vx, (int)g_abms[i].vy);
        launched = (uint8_t)(launched + 1);
    }
    sprintf(lines[8], "ACTIVE %u", (unsigned)launched);

    for (f = 1; f <= 10; ++f) {
        uint8_t wasAlive[ABM_SLOTS];
        g_sim.parity ^= 1;
        g_sim.turn = (uint8_t)((g_sim.turn + 1) & 3);
        g_sim.clock += 4;
        g_sim.end = 0x7FFFFFFFu;    /* no pass deadline in the harness    */
        for (i = 0; i < ABM_SLOTS; ++i) {
            wasAlive[i] = g_abms[i].alive;
        }
        entities_update_abms();
        /* Report arrivals in the frame's processing order, matching the
         * .bsc oracle's print order. */
        {
            uint8_t kk;
            for (kk = 0; kk < 4; ++kk) {
                uint8_t n = (uint8_t)(kk + g_sim.turn);
                uint8_t slot;
                if (n > 3) {
                    n = (uint8_t)(n - 4);
                }
                slot = (uint8_t)(n * 2 + g_sim.parity);
                if (wasAlive[slot] && g_abms[slot].alive == 0) {
                    char one[12];
                    sprintf(one, " %u,%u", (unsigned)f, (unsigned)slot);
                    if (strlen(arrivals) + strlen(one) < sizeof(arrivals)) {
                        strcat(arrivals, one);
                    }
                }
            }
        }
        for (i = 0; i < 5; ++i) {
            if (f == checkpoints[i]) {
                uint8_t j;
                uint8_t ac = 0;
                uint8_t row = (uint8_t)(9 + i * 3);
                sprintf(lines[row], "P%u %d,%d %d,%d %d,%d %d,%d",
                        (unsigned)f,
                        (int)g_abms[0].x, (int)g_abms[0].y,
                        (int)g_abms[1].x, (int)g_abms[1].y,
                        (int)g_abms[2].x, (int)g_abms[2].y,
                        (int)g_abms[3].x, (int)g_abms[3].y);
                sprintf(lines[row + 1], "Q%u %d,%d %d,%d %d,%d %d,%d",
                        (unsigned)f,
                        (int)g_abms[4].x, (int)g_abms[4].y,
                        (int)g_abms[5].x, (int)g_abms[5].y,
                        (int)g_abms[6].x, (int)g_abms[6].y,
                        (int)g_abms[7].x, (int)g_abms[7].y);
                for (j = 0; j < ABM_SLOTS; ++j) {
                    if (g_abms[j].alive) {
                        ac += 1;
                    }
                }
                sprintf(lines[row + 2], "N%u %u %u", (unsigned)f,
                        (unsigned)ac, (unsigned)g_expActive);
            }
        }
    }
    sprintf(lines[24], "A%s", arrivals);
    sprintf(lines[26], "DONE");

    /* Print everything now; the console overwrites any trail pixels. */
    for (i = 0; i < 27; ++i) {
        if (lines[i][0] != '\0') {
            neoSetCursor(0, i);
            printf("%s", lines[i]);
        }
    }

    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
