/*
 * limittest.c - Phase 23 explosion-slot-limit probe (throwaway).
 *
 * Verifies entities_create_explosion's oldest-slot reuse against the
 * CURRENT limit (EXP_SLOTS = 20, the arcade value) - i.e. the reuse
 * scans all 20 slots, not a stale 10.
 *
 * Rows:
 *   E=<n>     number of live explosions after filling past the limit
 *             (should be EXP_SLOTS = 20)
 *   R=<list>  the slot each of creates 21..25 landed in: with slots
 *             0..19 created in order, the oldest is slot 0, so the
 *             reuse must walk 0,1,2,3,4 (proves the scan covers all
 *             20 slots, not a stale smaller limit)
 *   A=<0/1>   slots 0 and 19 alive again after being reused/filled
 *   S=<list>  creation serials: slot 0 = 21 (the 21st blast), slot
 *             19 = 20, slot 5 = 6 (monotonic order bookkeeping)
 *   DONE
 *
 * Method: drive the real create path 25 times at distinct x positions
 * (each create increments g_expSerial).  After 20 creates every slot
 * is alive; creates 21..25 must retire the oldest (slots 0,1,2,3,4 in
 * turn) and reuse it.  No rendering context needed: the probe stubs
 * nothing but counts and reads slot state.
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"

#define PROBES 25

int main(void)
{
    uint8_t k;
    uint8_t live;
    uint8_t retired[PROBES];

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    g_sim.last = neoGetTimer32();
    g_sim.end = 0x7FFFFFFFu;

    for (k = 0; k < PROBES; ++k) {
        int16_t reused = -1;
        uint8_t i;

        entities_create_explosion((int16_t)(10 + k * 12), 60);
        /* The slot that received the new blast is the one carrying the
         * latest serial (a fresh slot for creates 1..20, the retired
         * oldest slot for 21..25). */
        for (i = 0; i < EXP_SLOTS; ++i) {
            if (g_explosions[i].order == g_expSerial) {
                reused = (int16_t)i;
                break;
            }
        }
        retired[k] = (uint8_t)(reused + 1);      /* 0 = not found */
    }

    live = 0;
    for (k = 0; k < EXP_SLOTS; ++k) {
        if (g_explosions[k].alive != 0) {
            live += 1;
        }
    }
    printf("E=%u\n", (unsigned)live);

    /* The first five retirees should be slots 0..4 in order. */
    printf("R=%u,%u,%u,%u,%u\n", (unsigned)retired[20],
           (unsigned)retired[21], (unsigned)retired[22],
           (unsigned)retired[23], (unsigned)retired[24]);

    /* After 25 creates: slots 0..4 hold blasts 21..25 (alive), slots
     * 5..19 hold blasts 6..20 (alive), slots 0..4's blasts 1..5 were
     * retired.  Every slot alive = 20 again. */
    printf("A=%u,%u\n",
           (unsigned)g_explosions[0].alive, (unsigned)g_explosions[19].alive);

    /* Serial ordering: slot 0's order must be the 21st created, slot
     * 19's the 20th, slot 5's the 6th. */
    printf("S=%lu,%lu,%lu\n", (unsigned long)g_explosions[0].order,
           (unsigned long)g_explosions[19].order,
           (unsigned long)g_explosions[5].order);
    printf("DONE");

    while (neoReadChar() == 0) {
        /* stay resident for the smoke script */
    }
    return 0;
}
