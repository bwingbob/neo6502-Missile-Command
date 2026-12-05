/*
 * blittest.c - Phase 7 parity harness (throwaway, like the others).
 *
 * Exercises the full blitter cache lifecycle with pixel probes whose
 * expected values derive from the .bsc draw semantics:
 *
 *   1. header check (graphics.gfx: flag 1, end 2048 <= $4000 -> silent)
 *   2. playfield + capture (cache = pristine strip rows 190-239)
 *   3. destroy city 2's pixels, repaint it (render_draw_city), patch ->
 *      cache refreshed from the repainted video
 *   4. wipe the whole scenery band, restore via the blit branch ->
 *      every probe back to its pristine value (verifies the patch:
 *      city 2's body comes from the patched cache region)
 *   5. seed a live low explosion, restore again -> the BASIC fallback
 *      redraws ridge/ground/cities/base across the band (probes equal)
 *
 * Layout: rows 0-6 probe lines, row 7 state.
 */

#include <stdio.h>
#include <string.h>

#include "game.h"
#include "entities.h"
#include "input.h"
#include "render.h"
#include "scenery.h"

int main(void)
{
    uint8_t ci;
    uint8_t p1;
    uint8_t p2;
    uint8_t p3;
    uint8_t p4;
    uint8_t p5;
    uint8_t p6;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    g_blitEnabled = 1;              /* the harness forces the cache on */
    g_ammoBase = 10;
    g_ammoReserve = 20;
    g_sim.last = neoGetTimer32();

    render_load_bank();
    scenery_blit_header_check();    /* silent on success */

    /* Pristine playfield + capture ( Begin.Playfield's scenery part). */
    neoCls();
    neoSetTextColour(7, 0);
    render_draw_background();
    for (ci = 0; ci < CITY_COUNT; ++ci) {
        g_cityAlive[ci] = 1;        /* the harness draws a live scene */
    }
    render_refresh_cities();
    render_draw_base(0);
    scenery_capture();

    /* Destroy city 2's pixels, repaint it, patch the cache.  The clear
     * box stops at the city art's bottom row: the band rows below are
     * static scenery the city draw does not own (the restore path
     * repaints them). */
    neoGfxColour(0);
    neoGfxSolid(1);
    neoDrawRect(g_cityX[2] - 8, 194, g_cityX[2] + 8, 205);
    render_draw_city(2);
    scenery_patch_city(g_cityX[2] - 8);

    /* Wipe the entire scenery band, restore via the blit branch. */
    neoGfxColour(0);
    neoGfxSolid(1);
    neoDrawRect(0, 190, 319, 239);
    scenery_restore_band(0, 190, 319, 239);

    p1 = neoReadPixel(115, 210);    /* city 2 body: from the PATCHED cache */
    p2 = neoReadPixel(35, 210);     /* city 0 body: pristine capture       */
    p3 = neoReadPixel(160, 199);    /* base roof                           */
    p4 = neoReadPixel(15, 199);     /* ridge (restored by the blit)        */
    p5 = neoReadPixel(160, 220);    /* ground fill                         */
    p6 = neoReadPixel(200, 195);    /* sky (cleared, stays 0)              */

    printf("P1=%u\n", (unsigned)p1);
    printf("P2=%u\n", (unsigned)p2);
    printf("P3=%u\n", (unsigned)p3);
    printf("P4=%u\n", (unsigned)p4);
    printf("P5=%u\n", (unsigned)p5);
    printf("P6=%u\n", (unsigned)p6);

    /* Fallback: a live low explosion forces the BASIC redraw branch. */
    g_explosions[0].alive = 1;
    g_explosions[0].y = 175;        /* low explosion: >= 170 disables blit */
    g_explosions[0].x = 200;
    g_expActive = 1;
    neoGfxColour(0);
    neoGfxSolid(1);
    neoDrawRect(0, 190, 319, 239);
    scenery_restore_band(0, 190, 319, 239);

    p1 = neoReadPixel(115, 210);
    p2 = neoReadPixel(35, 210);
    p3 = neoReadPixel(160, 199);
    p4 = neoReadPixel(15, 199);
    p5 = neoReadPixel(160, 220);

    printf("Q1=%u\n", (unsigned)p1);
    printf("Q2=%u\n", (unsigned)p2);
    printf("Q3=%u\n", (unsigned)p3);
    printf("Q4=%u\n", (unsigned)p4);
    printf("Q5=%u\n", (unsigned)p5);

    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
