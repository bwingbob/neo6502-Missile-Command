/*
 * smarttest.c - Phase 11 (smart missile sprite head + arcade dodge)
 * verification harness (throwaway).
 *
 * Phases:
 *   A. spawn a kind-2 smart enemy through the real spawn path, drive
 *      the real Update.Enemies, read back its sprite (enemy slot n
 *      rides firmware sprite slot 3+n, image $90) with neoSpritePos.
 *   B. plant an explosion directly on the bomb's path; the arcade
 *      dodge must swerve: the next batch's step must deviate from the
 *      straight-line velocity step.
 *   C. smart bombs paint no trail: sample pixels at the bomb's past
 *      positions and report the highest ink found (0 = clean).
 *   D. the full-polyline repaint path (Redraw.Dynamic -> Draw.Enemy.
 *      Trail) must also skip smart bombs; a row scan across the mid
 *      path reports the number of trail-colour (5) pixels.
 *
 * Rows:
 *   P1=<x>,<y>   sprite position after 8 tracked updates
 *   ST=<dx>,<dy> actual step of the batch after the explosion planted
 *   DODGE=<0/1>  1 when the step deviates from the velocity step
 *   RBn=<byte>   raw pixel bytes along the travelled path
 *   TR=<byte>    clear-sky control probe (background only)
 *   RD=<count>   trail-colour pixels on the mid path after a full
 *                dynamic redraw (0 = the repaint draws no trail)
 *   C*=...       arcade ground-art probes: CA city roof, CT city tower,
 *                CB band, DT dome tip, DB dome body (alive), then city
 *                3 killed: CR rubble, CN crater notch, CP band top;
 *                then the base damaged (HM mound, HT tubes gone) and
 *                repaired (HR tip back)
 *   DONE
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"
#include "input.h"
#include "render.h"
#include "ui.h"

static void sim_frame(void)
{
    g_sim.parity ^= 1;
    g_sim.turn = (g_sim.turn + 1) & 3;
    g_sim.turn5 = (g_sim.turn5 + 1) % 5;
    g_sim.clock += 4;
    g_sim.end = 0x7FFFFFFFu;
    entities_update_enemies();
}

int main(void)
{
    int16_t sx;
    int16_t sy;
    int16_t px0;
    int16_t py0;
    int16_t ex0;
    int16_t ey0;
    int16_t edx;
    int16_t edy;
    int16_t adx;
    int16_t ady;
    uint8_t k;
    uint8_t ink;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    g_wave = 7;                     /* smart-capable wave (< 9: no up) */
    g_ammoBase = 10;
    g_ammoReserve = 20;
    g_aim.x = 20;                   /* park the crosshair out of the way */
    g_aim.y = 20;
    g_sim.last = neoGetTimer32();

    render_load_bank();
    render_init_sprites();
    neoCls();
    neoSetTextColour(7, 0);
    render_draw_background();
    for (k = 0; k < CITY_COUNT; ++k) {
        g_cityAlive[k] = 1;         /* the harness draws a live scene */
    }
    render_refresh_cities();
    render_draw_base(0);
    neoSpriteSet(0, g_aim.x, g_aim.y, 0, 0, NEO_ANCHOR_C);

    /* A smart missile falling toward city 2. */
    entities_spawn_enemy_at(0, 2, 2, g_cityX[2], 160, 60);
    g_enemyN = 1;
    sim_frame();
    for (k = 0; k < 8; ++k) {
        sim_frame();
    }
    neoSpritePos(3, &sx, &sy);
    printf("P1=%d,%d\n", (int)sx, (int)sy);

    /* Phase B: plant an explosion just below the bomb (inside peek
     * range, outside the kill radius), then measure the next batch's
     * step against the straight-line velocity step.  The explosion's
     * radius is set directly (update_explosions is not part of this
     * harness's loop, so it neither grows nor kills). */
    px0 = g_enemies[0].x;
    py0 = g_enemies[0].y;
    entities_create_explosion(px0, (int16_t)(py0 + 20));
    g_explosions[g_expNew].radius = 13;
    ex0 = g_enemies[0].x;
    ey0 = g_enemies[0].y;
    edx = g_enemies[0].vx * 4 / 256;
    edy = g_enemies[0].vy * 4 / 256;
    sim_frame();
    adx = g_enemies[0].x - ex0;
    ady = g_enemies[0].y - ey0;
    printf("ST=%d,%d\n", (int)adx, (int)ady);
    printf("DODGE=%u\n",
           (unsigned)((adx != edx || ady > edy + 2 || ady < edy - 2)
                          ? 1 : 0));

    /* Phase C: trail-free probe - sample the raw pixel bytes along
     * the bomb's travelled path and at a clear-sky control point. */
    for (k = 0; k < 6; ++k) {
        ink = neoReadPixel((int16_t)(px0 + (k & 1) * 2 - 1),
                           (int16_t)(py0 - 14 + k * 6));
        printf("RB%u=%02X\n", (unsigned)k, (unsigned)ink);
    }
    printf("TR=%02X\n", (unsigned)neoReadPixel(200, 100));

    /* Phase D: the Redraw.Dynamic full-polyline path (render_draw_
     * enemy_trail) must not paint smart bombs either.  The bomb's
     * path spawn->head is straight (no vertices were added), so a
     * scan across the row halfway between spawn and head finds the
     * trail exactly once if it is drawn.  The planted explosion's
     * ring (centre y = py0+20, radius 13) cannot reach this row. */
    {
        int16_t midY = (int16_t)((g_enemies[0].sy + g_enemies[0].y) / 2);
        int16_t x1 = g_enemies[0].sx;
        int16_t x2 = g_enemies[0].x;
        int16_t lo = (x1 < x2) ? x1 : x2;
        int16_t hi = (x1 < x2) ? x2 : x1;
        int16_t t;
        uint8_t hits = 0;

        if (lo < 2) {
            lo = 2;
        }
        if (hi > 317) {
            hi = 317;
        }
        render_redraw_dynamic();
        for (t = lo; t <= hi; ++t) {
            if (neoReadPixel(t, midY) == 5) {
                hits += 1;
            }
        }
        printf("RD=%u\n", (unsigned)hits);
    }

    /* Phase E: the arcade ground art (measured from the capture,
     * frame 0).  Palette probes: city green 10 = 0x0A, band blue
     * 4 = 0x04, black 0.  City 1 sits at x35 (left edge 23), the dome
     * on 160, city 3 at x115 (left edge 103). */
    printf("CA=%02X\n", (unsigned)neoReadPixel(30, 204));
    printf("CT=%02X\n", (unsigned)neoReadPixel(27, 198));
    printf("CB=%02X\n", (unsigned)neoReadPixel(60, 208));
    printf("DT=%02X\n", (unsigned)neoReadPixel(160, 195));
    printf("DB=%02X\n", (unsigned)neoReadPixel(150, 204));
    g_cityAlive[2] = 0;
    render_draw_city(2);
    printf("CR=%02X\n", (unsigned)neoReadPixel(103, 204));
    printf("CN=%02X\n", (unsigned)neoReadPixel(111, 208));
    printf("CP=%02X\n", (unsigned)neoReadPixel(110, 206));
    render_draw_base(1);            /* damaged: mound, tubes gone     */
    printf("HM=%02X\n", (unsigned)neoReadPixel(160, 204));
    printf("HT=%02X\n", (unsigned)neoReadPixel(150, 206));
    render_draw_base(0);            /* repaired: tip back             */
    printf("HR=%02X\n", (unsigned)neoReadPixel(160, 195));
    printf("DONE");

    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
