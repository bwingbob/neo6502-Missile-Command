/*
 * redtest.c - Phase 6 parity harness (throwaway, like the others).
 *
 * Exercises the deferred-repaint chain exactly as the game runs it:
 * an explosion kills an enemy during a deferred update pass, the trail
 * clear requests a repaint, and Redraw.Dynamic repaints the surviving
 * ABM trail and explosion while leaving the dead enemy's trail cleared.
 *
 * Pixel probes (values derived from the .bsc draw semantics; the EFLA
 * rasterizer puts the ABM line at x=116 on y=125 and the enemy trail
 * at x=120 on y=125):
 *   P1=3   (116,125)  ABM trail pixel inside the cleared bbox: repainted
 *   P2=0   (120,125)  dead enemy's trail pixel: stays cleared
 *   P3=3   (130,148)  ABM trail outside the clear: untouched
 *   P4=14  (130,110)  explosion body
 *   P5=0   (105,43)   cleared background
 *   A-1             ammo dots flagged for redraw by Redraw.Dynamic
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"
#include "input.h"
#include "render.h"

int main(void)
{
    uint8_t p1;
    uint8_t p2;
    uint8_t p3;
    uint8_t p4;
    uint8_t p5;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;

    /* ABM slot 0 in flight at (100,100): trail (160,196) -> (100,100). */
    g_abms[0].alive = 1;
    g_abms[0].x = 100;
    g_abms[0].y = 100;
    g_abms[0].tx = 100;
    g_abms[0].ty = 100;
    g_abmActive = 1;
    g_abms[0].lastTick = 0;

    /* Enemy 0 with a straight trail (115,135) -> (125,115). */
    g_enemies[0].alive = 1;
    g_enemies[0].kind = 0;
    g_enemies[0].sx = 115;
    g_enemies[0].sy = 135;
    g_enemies[0].x = 125;
    g_enemies[0].y = 115;
    g_enemies[0].vtxN = 0;
    g_enemies[0].drawnX = 125;
    g_enemies[0].drawnY = 115;
    g_enemyN = 1;

    /* Explosion at (130,110), radius 8, stage 2 drawn: kills the enemy
     * (d2 = 50 <= hit2). */
    g_explosions[0].alive = 1;
    g_explosions[0].x = 130;
    g_explosions[0].y = 110;
    g_explosions[0].age = 0;
    g_explosions[0].radius = 8;
    g_explosions[0].hit = 11;
    g_explosions[0].hit2 = 121;
    g_explosions[0].dodge = 18;
    g_explosions[0].dodge2 = 324;
    g_explosions[0].drawn = 2;
    g_explosions[0].lastTick = 0;
    g_expActive = 1;

    /* Simulate the mid-pass deferral, then run the real kill chain. */
    g_redrawDefer = 1;
    g_sim.clock = 4;
    g_sim.end = 0x7FFFFFFFu;
    entities_update_explosions();

    /* End of pass: flush the deferred repaint. */
    g_redrawDefer = 0;
    if (g_redrawPending) {
        g_redrawPending = 0;
        render_redraw_dynamic();
    }

    p1 = neoReadPixel(116, 125);
    p2 = neoReadPixel(120, 125);
    p3 = neoReadPixel(130, 148);
    p4 = neoReadPixel(130, 110);
    p5 = neoReadPixel(105, 43);

    printf("P1=%u\n", (unsigned)p1);
    printf("P2=%u\n", (unsigned)p2);
    printf("P3=%u\n", (unsigned)p3);
    printf("P4=%u\n", (unsigned)p4);
    printf("P5=%u\n", (unsigned)p5);
    printf("A%ld\n", (long)g_ammoDrawn);
    printf("E%s\n", g_dbgEvents);

    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
