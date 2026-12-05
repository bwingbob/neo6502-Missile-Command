/*
 * expltest.c - explosion shape/lifetime probe (throwaway).
 *
 * Verifies the arcade octagon ring rendering pixel by pixel:
 *   - a blast drawn at radius 16 (sequence age 12 -> 13) leaves a
 *     HOLLOW ring: the cardinal point (x+16,y) painted, (x+8,y) not,
 *     the diagonal (x+12,y+12) on the ring (dx meets dy at 12 for
 *     R=16), the centre not.
 *   - stepping the sequence to age 19 (radius 8) erases the outer
 *     rings: (x+16,y) cleared.
 *   - the colour cycles red (1) / orange (11) across the ring.
 *
 * Rows (1 = pass):
 *   P1  ring point (x+16,y) painted
 *   P2  hollow at (x+8,y)
 *   P3  diagonal (x+12,y+12) painted
 *   P4  centre (x,y) hollow
 *   P5  outer point erased after shrinking
 *   P6  ring colour is the blast ink (14)
 *   DONE
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"
#include "render.h"

static uint8_t probe_ok(int16_t x, int16_t y)
{
    uint8_t p = neoReadPixel(x, y);

    return (uint8_t)(p != 0);
}

int main(void)
{
    uint8_t p1;
    uint8_t p2;
    uint8_t p3;
    uint8_t p4;
    uint8_t p5;
    uint8_t p6;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;

    /* A blast centred at (160,120), drawn at sequence age 12 (the band
     * from radius 14 to 16 paints rings 15 and 16). */
    g_explosions[0].x = 160;
    g_explosions[0].y = 120;
    g_explosions[0].age = 12;
    g_explosions[0].drawn = 14;
    render_draw_explosion(0);

    p1 = probe_ok(176, 120);            /* (x+16, y): on the ring   */
    p2 = (uint8_t)(probe_ok(168, 120) == 0);   /* (x+8, y): hollow  */
    p3 = probe_ok(172, 132);            /* (x+12, y+12): the corner */
    p4 = (uint8_t)(probe_ok(160, 120) == 0);   /* centre: hollow    */
    {
        uint8_t col = neoReadPixel(176, 120);

        p6 = (uint8_t)(col == 14);
    }

    /* Step the sequence to age 19 (radius 8) through the game's real
     * shrink path (clear_explosion_frame erases the drawn band 16..9). */
    g_explosions[0].age = 19;
    g_explosions[0].drawn = 16;
    entities_clear_explosion_frame(0);
    p5 = (uint8_t)(probe_ok(176, 120) == 0);

    /* Leave the complete radius-16 octagon on screen for the visual
     * check (the smoke work dir keeps the screenshot). */
    {
        extern void render_explosion_band(int16_t x, int16_t y,
                                          int16_t a, int16_t b);
        render_explosion_band(160, 120, 0, 16);
    }

    printf("P1=%u\n", (unsigned)p1);
    printf("P2=%u\n", (unsigned)p2);
    printf("P3=%u\n", (unsigned)p3);
    printf("P4=%u\n", (unsigned)p4);
    printf("P5=%u\n", (unsigned)p5);
    printf("P6=%u\n", (unsigned)p6);
    printf("DONE");

    while (neoReadChar() == 0) {
        /* stay resident for the smoke script */
    }
    return 0;
}
