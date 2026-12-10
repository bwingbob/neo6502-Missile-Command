/*
 * sprite32test.c - minimal 32x32 sprite verification harness.
 *
 * Question: do 32x32 bank sprites (images $C0-$FF) composite at the
 * correct size on this firmware/emulator build?  make_sprites.py
 * carries an old note saying 32x32 sprite-layer sprites composite at
 * the wrong size; this harness settles it empirically.
 *
 * The harness loads its OWN bank (test32.gfx: one 32x32 sprite - a red
 * field with a white border and diagonals) so the game's graphics.gfx
 * is never touched, then draws the SAME image three ways:
 *
 *   A. image draw (graphics fn 7) at (28, 40)
 *   B. sprite layer slot 0 at (120, 100)
 *   C. sprite layer slot 1 at (220, 150)
 *
 * If a 32x32 image composites correctly, all three appear as 32x32
 * red squares with white borders.  A wrong-size compositing shows as
 * 16x16 (or clipped/stretched) squares.
 *
 * Rows:
 *   E=<bank load error>   P=<slot0 x>,<y>   DONE
 */

#include <stdio.h>

#include "game.h"
#include "render.h"
#include "scenery.h"

#include <stdlib.h>

int main(void)
{
    static uint8_t name[16];
    static const char bank[] = "test32.gfx";
    uint8_t i;
    int16_t sx;
    int16_t sy;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;

    /* Load the test bank (same call as render_load_bank). */
    for (i = 0; bank[i] != '\0'; ++i) {
        name[i + 1] = (uint8_t)bank[i];
    }
    name[0] = i;
    NEO_SET16(0, (uint16_t)name);
    NEO_SET16(2, 0xFFFF);
    NEO_CALL(3, 2);
    neoWait();
    printf("E=%u", (unsigned)NEO_ERR);

    /* A. image draw (graphics fn 7). */
    neoGfxSolid(0);
    neoDrawImage(28, 40, 0xC0);

    /* B/C. sprite layer. */
    neoSpriteSet(0, 120, 100, 0xC0, 0, NEO_ANCHOR_C);
    neoSpriteSet(1, 220, 150, 0xC0, 0, NEO_ANCHOR_C);

    neoSpritePos(0, &sx, &sy);
    printf("P=%d,%d", (int)sx, (int)sy);
    printf(" DONE");

    /* Stay on screen until the smoke script kills the emulator. */
    while (neoReadChar() == 0) {
    }
    return 0;
}
