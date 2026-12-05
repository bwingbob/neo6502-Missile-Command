/*
 * expltest.c - blast fill/erase probe (throwaway).
 *
 * Blasts render as bitmap fills (render_blast_fill: the arcade's
 * 3/8-rule octagon grouped into rects).  Probes:
 *
 *   P1  expansion to radius 16 paints (x+16,y) and the disc is solid:
 *       (x+8,y) painted, centre painted
 *   P2  the boundary is exact: (x+17,y) untouched
 *   P3  the corner (x+12,y+12) painted
 *   P4  shrink to radius 8 erases (x+16,y) and (x+12,y+12), keeps
 *       (x+8,y) painted
 *   P5  centre still painted
 *   DONE
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"
#include "render.h"
#include "neo6502_api.h"

static uint8_t probe_p(int16_t x, int16_t y)
{
    return (uint8_t)(neoReadPixel(x, y) == 14);
}

static uint8_t probe_0(int16_t x, int16_t y)
{
    return (uint8_t)(neoReadPixel(x, y) == 0);
}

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

    /* A blast at (160,120) expanded to radius 16 (sequence age 13). */
    g_explosions[0].x = 160;
    g_explosions[0].y = 120;
    g_explosions[0].age = 13;
    g_explosions[0].radius = g_expRadiiPx[13];
    render_blast_fill(160, 120, 16, 14);

    p1 = (uint8_t)(probe_p(176, 120) && probe_p(168, 120) &&
                   probe_p(160, 120));
    p2 = probe_0(177, 120);
    p3 = probe_p(172, 132);

    /* Shrink to radius 8 (sequence age 19): erase the old disc, paint
     * the new one. */
    render_blast_fill(160, 120, 16, 0);
    render_blast_fill(160, 120, 8, 14);

    p4 = (uint8_t)(probe_0(176, 120) && probe_0(172, 132) &&
                   probe_p(168, 120));
    p5 = probe_p(160, 120);

    printf("P1=%u\n", (unsigned)p1);
    printf("P2=%u\n", (unsigned)p2);
    printf("P3=%u\n", (unsigned)p3);
    printf("P4=%u\n", (unsigned)p4);
    printf("P5=%u\n", (unsigned)p5);
    printf("DONE");

    while (neoReadChar() == 0) {
        /* stay resident for the smoke script */
    }
    return 0;
}
