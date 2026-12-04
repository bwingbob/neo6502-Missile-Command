/*
 * main.c - Missile Command C port: skeleton gate (Phase 0/2, port-to-c-plan.md).
 *
 * Build with build.sh (Linux/WSL) or build.ps1 (Windows + WSL).  Run with:
 *   neo mc.neo
 *
 * This is the Phase 0 gate program: it proves the multi-source build, the
 * vendor runtime, packaging, and the scripted smoke check before any game
 * code is ported.  The simulation clock port lands here in Phase 2.
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"

int main(void)
{
    uint8_t width;
    uint8_t height;
    uint8_t major;
    uint8_t minor;
    uint8_t patch;
    uint8_t pad;

    /* Paper colour 0x90 is masked to palette index 0 (black); console cells
     * stay black so later graphics are unobstructed (skill runtime.md). */
    neoSetTextColour(INK_LIGHT_GREY, PAPER_BLACK_TRANSP);
    neoCls();

    printf("Missile Command C port\n");
    printf("skeleton build (c-port phase 0)\n");
    printf("\n");

    neoGetVersion(&major, &minor, &patch);
    printf("Firmware API: %u.%u.%u\n", (unsigned)major, (unsigned)minor,
           (unsigned)patch);

    neoGetScreenSize(&width, &height);
    printf("Console: %ux%u\n", (unsigned)width, (unsigned)height);

    /* Touch the entity arrays so the linker keeps them and the map shows
     * their footprint.  Real state init arrives with Phase 5. */
    printf("Slots: %u enemies, %u ABMs, %u explosions\n",
           (unsigned)(sizeof(g_enemies) / sizeof(g_enemies[0])),
           (unsigned)(sizeof(g_abms) / sizeof(g_abms[0])),
           (unsigned)(sizeof(g_explosions) / sizeof(g_explosions[0])));

    pad = neoController();
    printf("Pad bits: $%02X\n", (unsigned)pad);
    printf("Press a key to return.\n");

    while (neoReadChar() == 0) {
        /* Poll the keyboard queue; nothing blocks here. */
    }

    if (NEO_ERR != 0) {
        printf("ERROR: last API call (code %u)\n", (unsigned)NEO_ERR);
    }

    return 0;
}
