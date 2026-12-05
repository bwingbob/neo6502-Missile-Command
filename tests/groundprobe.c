/*
 * groundprobe.c - ground-blast shrink/erase repair probe (throwaway).
 *
 * Drives two ground blasts (over city x=115 and x=245) through the REAL
 * update path (round-robin schedule, catch-up clock) and checks:
 *
 *   M1  mid-sequence the disc is painted over the city (115,200)=14
 *   M2  the outer band already erased during shrink (131,200)=0
 *   G1  after expiry the ground band is restored at (115,208)=4
 *   G2  ... and at (245,208)=4
 *   G3  the city bitmap is redrawn (115,202) neither black nor peach
 *   DONE
 *
 * Waits for a keypress between the mid-sequence and expiry phases so
 * the smoke script can screenshot the mid-shrink state.
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"
#include "render.h"
#include "scenery.h"

static uint8_t px_is(int16_t x, int16_t y, uint8_t c)
{
    return (uint8_t)(neoReadPixel(x, y) == c);
}

int main(void)
{
    uint32_t f;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    g_sim.last = neoGetTimer32();
    g_sim.end = 0x7FFFFFFFu;

    render_load_bank();
    render_init_sprites();
    neoCls();
    neoSetTextColour(7, 0);
    render_draw_background();
    for (f = 0; f < CITY_COUNT; ++f) {
        g_cityAlive[f] = 1;
    }
    render_refresh_cities();
    render_draw_base(0);
    scenery_capture();

    entities_create_explosion(115, 200);
    entities_create_explosion(245, 195);

    /* Run the real schedule until both blasts are mid-shrink. */
    for (f = 0; f < 40; ++f) {
        g_sim.clock += 4;
        entities_update_explosions();
        if (g_explosions[0].age >= 18) {
            break;
        }
    }
    printf("M1=%u\n", (unsigned)px_is(115, 200, 14));
    printf("M2=%u\n", (unsigned)px_is(131, 200, 0));
    printf("MID");
    while (neoReadChar() == 0) {
        /* hold for the mid-shrink screenshot */
    }

    /* Continue through expiry. */
    for (f = 0; f < 60; ++f) {
        g_sim.clock += 4;
        entities_update_explosions();
        if (g_explosions[0].alive == 0 && g_explosions[1].alive == 0) {
            break;
        }
    }
    printf("\nG1=%u\n", (unsigned)px_is(115, 208, 4));
    printf("G2=%u\n", (unsigned)px_is(245, 208, 4));
    printf("G3=%u\n",
           (unsigned)(neoReadPixel(115, 202) != 0 &&
                      neoReadPixel(115, 202) != 14));
    printf("DONE");

    while (neoReadChar() == 0) {
        /* stay resident for the smoke script */
    }
    return 0;
}
