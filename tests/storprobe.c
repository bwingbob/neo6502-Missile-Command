/*
 * storprobe.c - isolates the hardware-layout storage probe steps.
 *
 * Run with the emulator storage set to a folder that contains ONLY the
 * msl-cmd/ subfolder (the hardware layout).  Prints each step so a
 * crash pinpoints the failing call:
 *   BEFORE      program entered main
 *   PROBE=n     fopen("msl-cmd/graphics.gfx") n=1 when found
 *   CHDIR=r     chdir("msl-cmd") r=0 on success
 *   HIGS=n      fopen("HIGS") after the chdir (0 = none, expected)
 *   GLOAD       the real render_load_bank() API call
 *   BLITCHK     scenery_blit_header_check()
 *   SPR         render_init_sprites()
 *   DONE
 */

#include <stdio.h>
#include <unistd.h>
#include "game.h"
#include "render.h"
#include "scenery.h"

int main(void)
{
    FILE *f;
    int r;

    neoSetTextColour(7, 0);
    neoCls();
    printf("BEFORE\n");

    f = fopen("msl-cmd/graphics.gfx", "r");
    printf("PROBE=%d\n", f != NULL);
    if (f != NULL) {
        fclose(f);
    }

    r = chdir("msl-cmd");
    printf("CHDIR=%d\n", r);

    f = fopen("HIGS", "r");
    printf("HIGS=%d\n", f != NULL);
    if (f != NULL) {
        fclose(f);
    }

    render_load_bank();
    printf("GLOAD=%u\n", (unsigned)NEO_ERR);

    scenery_blit_header_check();
    printf("BLITCHK\n");

    render_init_sprites();
    printf("SPR\n");

    printf("DONE");

    while (neoReadChar() == 0) {
        /* stay resident for the smoke script */
    }
    return 0;
}
