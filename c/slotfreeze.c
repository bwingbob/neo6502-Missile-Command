/*
 * slotfreeze.c - probe: do explosion slots 10..19 ever update?
 *
 * The update schedule picks i = (k + turn5) % 5 * 2 + parity, which only
 * ever reaches slots 0..9.  This probe fills 12 slots (0..11), then runs
 * 300 frames of the main-loop rotation (parity flip, turn5 cycle,
 * clock += 4, deadline disabled) and reports age/radius/alive for slots
 * 0, 5, 10, 11.  Slots 10/11 frozen = the user's stuck-blast bug.
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"

int main(void)
{
    uint32_t f;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    g_sim.last = neoGetTimer32();
    g_sim.end = 0x7FFFFFFFu;

    for (f = 0; f < 12; ++f) {
        entities_create_explosion((int16_t)(20 + f * 25), 100);
    }

    for (f = 0; f < 300; ++f) {
        g_sim.parity ^= 1;
        g_sim.turn5 = (uint8_t)((g_sim.turn5 + 1) % 5);
        g_sim.clock += 4;
        entities_update_explosions();
        if (f == 30 || f == 60 || f == 120 || f == 240 || f == 299) {
            printf("F%lu 0:%u/%u/%u 5:%u/%u/%u 10:%u/%u/%u 11:%u/%u/%u\n",
                   (unsigned long)(f + 1),
                   (unsigned)g_explosions[0].alive,
                   (unsigned)g_explosions[0].radius,
                   (unsigned)g_explosions[0].age,
                   (unsigned)g_explosions[5].alive,
                   (unsigned)g_explosions[5].radius,
                   (unsigned)g_explosions[5].age,
                   (unsigned)g_explosions[10].alive,
                   (unsigned)g_explosions[10].radius,
                   (unsigned)g_explosions[10].age,
                   (unsigned)g_explosions[11].alive,
                   (unsigned)g_explosions[11].radius,
                   (unsigned)g_explosions[11].age);
        }
    }
    printf("DONE");

    while (neoReadChar() == 0) {
        /* stay resident for the smoke script */
    }
    return 0;
}
