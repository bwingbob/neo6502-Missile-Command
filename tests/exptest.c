/*
 * exptest.c - Phase 5b parity harness (throwaway, like abmtest.c).
 *
 * Seeds 3 explosions through the real entities_create_explosion() and 7
 * enemies with fixed positions chosen to exercise the collision kernel's
 * boundaries, drives entities_update_explosions() with the same turn5/
 * parity rotation the main loop uses, and prints per-checkpoint explosion
 * state plus accumulated kill/death events.  Compared line by line
 * against the .bsc oracle (expref.bsc).
 *
 * Layout (53x30 console, cursor positioned, no scrolling):
 *   rows 0-2   X<slot> <x>,<y>          explosion seeds
 *   rows 3-9   E<slot> <x>,<y>          enemy seeds (slot 7 parked)
 *   rows 9-20  C<f> <a,r,al> x3          f = 2..24 step 2
 *   row  21    K <f>:<enemy> ...        kills, accumulated
 *   row  22    D <f>:<slot> ...         explosion deaths, accumulated
 *                                        (the round-robin blast schedule
 *                                        puts them at f=31+; the run
 *                                        goes to 40 to capture them)
 *   row  23    ACTIVE <n>
 *   row  24    DONE
 */

#include <stdio.h>
#include <string.h>

#include "game.h"
#include "entities.h"

static const int16_t expSeeds[3][2] = {
    { 160, 100 }, { 30, 210 }, { 290, 40 }
};
static const int16_t enemySeeds[7][2] = {
    { 152, 100 },               /* hit at the first update (d2=64<=121) */
    { 160, 110 },               /* d2=100<=121                          */
    { 200, 100 },               /* dx=40: never inside h<=17            */
    { 160, 90 },                /* d2=100, negative dy                  */
    { 146, 100 },               /* d2=196 == h2 exactly at radius 11    */
    { 35, 210 },                /* inside the ground-level skip radius  */
    { 145, 100 }                /* d2=225 == h2 exactly at radius 12    */
};

static char lines[25][50];
static char kills[46];
static char deaths[30];

int main(void)
{
    uint8_t i;
    uint32_t f;
    static const uint32_t checkpoints[12] = {
        2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24
    };

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;             /* deterministic: no mouse input      */
    g_sim.last = neoGetTimer32();

    for (i = 0; i < 3; ++i) {
        entities_create_explosion(expSeeds[i][0], expSeeds[i][1]);
        sprintf(lines[i], "X%u %d,%d", (unsigned)i,
                (int)g_explosions[i].x, (int)g_explosions[i].y);
    }
    for (i = 0; i < 7; ++i) {
        g_enemies[i].alive = 1;
        g_enemies[i].x = enemySeeds[i][0];
        g_enemies[i].y = enemySeeds[i][1];
        sprintf(lines[3 + i], "E%u %d,%d", (unsigned)i,
                (int)g_enemies[i].x, (int)g_enemies[i].y);
    }
    g_enemyN = 7;

    for (f = 1; f <= 40; ++f) {
        uint8_t wasExp[EXP_SLOTS];
        uint8_t wasEnemy[MAX_ENEMIES];
        g_sim.parity ^= 1;
        g_sim.turn = (uint8_t)((g_sim.turn + 1) & 3);
        g_sim.turn5 = (uint8_t)((g_sim.turn5 + 1) % 5);
        g_sim.clock += 4;
        g_sim.end = 0x7FFFFFFFu;
        for (i = 0; i < EXP_SLOTS; ++i) {
            wasExp[i] = g_explosions[i].alive;
        }
        for (i = 0; i < MAX_ENEMIES; ++i) {
            wasEnemy[i] = g_enemies[i].alive;
        }
        entities_update_explosions();
        for (i = 0; i < MAX_ENEMIES; ++i) {
            if (wasEnemy[i] && g_enemies[i].alive == 0) {
                char one[10];
                sprintf(one, " %u:%u", (unsigned)f, (unsigned)i);
                if (strlen(kills) + strlen(one) < sizeof(kills)) {
                    strcat(kills, one);
                }
            }
        }
        for (i = 0; i < EXP_SLOTS; ++i) {
            if (wasExp[i] && g_explosions[i].alive == 0) {
                char one[10];
                sprintf(one, " %u:%u", (unsigned)f, (unsigned)i);
                if (strlen(deaths) + strlen(one) < sizeof(deaths)) {
                    strcat(deaths, one);
                }
            }
        }
        for (i = 0; i < 12; ++i) {
            if (f == checkpoints[i]) {
                sprintf(lines[9 + i],
                        "C%u %d,%u,%d,%u %d,%u,%d,%u %d,%u,%d,%u",
                        (unsigned)f,
                        (int)g_explosions[0].age,
                        (unsigned)g_explosions[0].radius,
                        (int)g_explosions[0].drawn,
                        (unsigned)g_explosions[0].alive,
                        (int)g_explosions[1].age,
                        (unsigned)g_explosions[1].radius,
                        (int)g_explosions[1].drawn,
                        (unsigned)g_explosions[1].alive,
                        (int)g_explosions[2].age,
                        (unsigned)g_explosions[2].radius,
                        (int)g_explosions[2].drawn,
                        (unsigned)g_explosions[2].alive);
            }
        }
    }
    sprintf(lines[21], "K%s", kills);
    sprintf(lines[22], "D%s", deaths);
    sprintf(lines[23], "ACTIVE %u", (unsigned)g_expActive);
    sprintf(lines[24], "DONE");

    for (i = 0; i < 25; ++i) {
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
