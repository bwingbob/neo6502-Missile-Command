/*
 * Neo6502 C starter for cc65.
 *
 * Build with build.sh (Linux/WSL) or build.ps1 (Windows + WSL).  Run with:
 *   neo main.neo
 *
 * The program prints through the cc65 none.lib console driver, draws with
 * the typed wrappers in neo6502_api.c, and waits for a key before returning
 * to NeoBASIC.
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdio.h>
#include "neo6502_api.h"

static void fail(const char *what)
{
    printf("ERROR: %s (code %u)\n", what, (unsigned)NEO_ERR);
}

int main(void)
{
    uint8_t width;
    uint8_t height;
    uint8_t major;
    uint8_t minor;
    uint8_t patch;
    uint8_t pad;

    /* Paper colour 0x90 is masked to palette index 0 (black); using it keeps
     * the console cells black so graphics drawn afterwards are unobstructed. */
    neoSetTextColour(INK_LIGHT_GREY, PAPER_BLACK_TRANSP);
    neoCls();

    printf("Neo6502 C starter\n");
    printf("cc65 + none.lib + api.lib\n");
    printf("\n");

    neoGetVersion(&major, &minor, &patch);
    printf("Firmware API: %u.%u.%u\n", (unsigned)major, (unsigned)minor,
           (unsigned)patch);

    neoGetScreenSize(&width, &height);
    printf("Console: %ux%u\n", (unsigned)width, (unsigned)height);

    /* Graphics are a separate 320x240 byte-per-pixel layer. */
    neoGfxDefaults(0, 7, 0, 1, 0);
    neoGfxColour(10);
    neoGfxSolid(1);
    neoDrawRect(8, 100, 120, 180);
    neoGfxSolid(0);
    neoDrawLine(8, 100, 120, 180);
    neoDrawText(8, 188, "graphics text");

    /* The default controller combines WASD/arrows + ZXCV/OPKL and a pad. */
    pad = neoController();
    printf("\nPad bits: $%02X\n", (unsigned)pad);
    printf("Press a key to return.\n");

    while (neoReadChar() == 0) {
        /* Poll the keyboard queue. */
    }

    if (NEO_ERR != 0) {
        fail("last API call");
    }

    return 0;
}
