/*
 * smarttest.c - Phase 11 (smart missile sprite head) harness (throwaway).
 *
 * Spawns a kind-2 smart enemy through the real spawn path, drives the
 * real Update.Enemies, and reads back its sprite (enemy slot n rides
 * firmware sprite slot 3+n, image $90) with neoSpritePos.
 *
 * Rows:
 *   P0=<x>,<y>   sprite position right after the first update (matches
 *                the enemy position)
 *   P1=<x>,<y>   after several more updates: tracks the moving head
 *   DONE         (screenshot shows the magenta half-diamond over the
 *                trail)
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"
#include "input.h"
#include "render.h"
#include "ui.h"

int main(void)
{
    int16_t sx;
    int16_t sy;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    g_wave = 7;                     /* smart-capable wave */
    g_ammoBase = 10;
    g_ammoReserve = 20;
    g_sim.last = neoGetTimer32();

    render_load_bank();
    render_init_sprites();
    neoCls();
    neoSetTextColour(7, 0);
    render_draw_background();
    render_refresh_cities();
    render_draw_base(0);

    /* A smart missile falling toward city 2. */
    entities_spawn_enemy_at(0, 2, 2, g_cityX[2], 160, 60);
    g_enemyN = 1;

    g_sim.parity ^= 1;
    g_sim.turn = (g_sim.turn + 1) & 3;
    g_sim.turn5 = (g_sim.turn5 + 1) % 5;
    g_sim.clock += 4;
    g_sim.end = 0x7FFFFFFFu;
    entities_update_enemies();

    neoSpritePos(3, &sx, &sy);
    printf("P0=%d,%d\n", (int)sx, (int)sy);

    /* Several more frames: the sprite must track the head. */
    {
        uint8_t k;
        for (k = 0; k < 8; ++k) {
            g_sim.parity ^= 1;
            g_sim.turn = (g_sim.turn + 1) & 3;
            g_sim.turn5 = (g_sim.turn5 + 1) % 5;
            g_sim.clock += 4;
            g_sim.end = 0x7FFFFFFFu;
            entities_update_enemies();
        }
    }
    neoSpritePos(3, &sx, &sy);
    printf("P1=%d,%d\n", (int)sx, (int)sy);
    printf("DONE");

    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
