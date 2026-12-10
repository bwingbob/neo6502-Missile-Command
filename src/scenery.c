/*
 * scenery.c - blitter scenery cache (Phase 7) and the .bsc BASIC restore
 * fallback (Restore.Scenery.Band, lines 1726-1763).
 *
 * .bsc mapping (missile_command.bsc is the source of truth):
 *   Blit.Wait        -> scenery_blit_wait (busy-query loop + fatal errors)
 *   Blit.Simple      -> scenery_blit_simple (param block + fatal errors)
 *   Blit.Cache.Patch -> scenery_patch_city (complex blit, video -> cache)
 *
 * Every blitter error prints "BLITTER ERROR n" and ends the program,
 * exactly like the .bsc (failures are never silent).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "scenery.h"
#include "render.h"
#include "entities.h"

/* .bsc blit.area (alloc 24 at boot): src descriptor + dst descriptor. */
static uint8_t blitArea[24];

/* ------------------------------------------------------------------ */
/* Blit.Wait / Blit.Simple (lines 1670-1696)                            */
/* ------------------------------------------------------------------ */

/* .bsc: print "BLITTER ERROR n" and end. */
static void scenery_blit_error(void)
{
    printf("BLITTER ERROR %u\n", (unsigned)NEO_ERR);
    exit(0);                        /* .bsc end */
}

/* .bsc Blit.Wait: poll command acceptance, issue the busy query, wait
 * for acceptance, check DERROR, repeat until the blitter is idle. */
static void scenery_blit_wait(void)
{
    uint8_t busy;

    do {
        while (NEO_CMD != 0) {
            /* acceptance */
        }
        NEO_FN = 1;
        NEO_CMD = API_GROUP_BLITTER;
        while (NEO_CMD != 0) {
            /* acceptance */
        }
        if (NEO_ERR != 0) {
            scenery_blit_error();
        }
        busy = NEO_GET8(0);
    } while (busy != 0);
}

/* .bsc Blit.Simple: wait, write the parameter block, issue function 2,
 * wait for acceptance, check DERROR, wait for DMA completion. */
static void scenery_blit_simple(uint8_t sp, uint16_t sa, uint8_t dp,
                                uint16_t da, uint16_t count)
{
    scenery_blit_wait();
    neoBlitSimple(sp, sa, dp, da, count);
    if (NEO_ERR != 0) {
        scenery_blit_error();
    }
    scenery_blit_wait();
}

/* ------------------------------------------------------------------ */
/* Blit.Cache.Patch (lines 1698-1724)                                   */
/* ------------------------------------------------------------------ */

/* Refresh the cached strip's city/base block (36 wide, video rows
 * 196-213) from the framebuffer after a repaint, via the complex blit.
 * The arcade city is 24 px wide (centre -12..+11) and the dome 30 px
 * (144..177), so one 36-wide patch covers either.
 *
 * The patch starts at row 196 on purpose: the dome's top row is 196
 * and the city towers start at 198, so rows 194-195 carry no art -
 * but ABM trails crossing just above the skyline do.  A patch that
 * included them would bake trail pixels into the cache at every ammo
 * change / city repaint, and Restore.Scenery.Band would repaint them
 * forever (the "couple of pixels at the top of the launcher"). */
void scenery_patch_city(int16_t x)
{
    uint16_t srcAddr;
    uint16_t dstAddr;

    if (g_blitValid == 0) {
        return;
    }
    memset(blitArea, 0, sizeof(blitArea));

    srcAddr = (uint16_t)(62720u + x);           /* video row 196      */
    blitArea[0] = (uint8_t)(srcAddr & 0xFF);
    blitArea[1] = (uint8_t)(srcAddr >> 8);
    blitArea[2] = NEO_PAGE_VIDEO0;
    blitArea[4] = 320 & 0xFF;                   /* stride             */
    blitArea[5] = 320 >> 8;
    blitArea[9] = 18;                           /* height             */
    blitArea[10] = 36;                          /* width              */

    dstAddr = (uint16_t)(0x4000u + 1920u + x);  /* cache row 196      */
    blitArea[12] = (uint8_t)(dstAddr & 0xFF);
    blitArea[13] = (uint8_t)(dstAddr >> 8);
    blitArea[14] = NEO_PAGE_GRAPHICS;
    blitArea[16] = 320 & 0xFF;
    blitArea[17] = 320 >> 8;
    /* Dst format LOW: write only the colour nibble, leaving the cache's
     * high nibble (the sprite plane - sprites ride the high nibble of
     * graphics memory) at its captured zero.  A whole-byte patch run
     * while a smart-bomb head sprite overlapped the strip stored the
     * sprite's pixels in the cache, and every later Restore.Scenery.
     * Band (any ground blast's erase) repainted them - the parked bomb
     * lingered over the city it had just killed. */
    blitArea[18] = NEO_BLTFMT_LOW;

    scenery_blit_wait();
    NEO_SET8(0, 0);                             /* action: copy       */
    NEO_SET16(1, (uint16_t)blitArea);
    NEO_SET16(3, (uint16_t)(blitArea + 12));
    NEO_CALL(API_GROUP_BLITTER, 3);
    while (NEO_CMD != 0) {
        /* acceptance */
    }
    if (NEO_ERR != 0) {
        scenery_blit_error();
    }
    scenery_blit_wait();
}

/* .bsc Begin.Playfield lines 839-842: capture the pristine strip once
 * the clean playfield (ridge, cities, base) is drawn.  Errors are fatal
 * in scenery_blit_simple, mirroring .bsc Blit.Simple. */
void scenery_capture(void)
{
    if (g_blitEnabled == 0) {
        return;
    }
    scenery_blit_simple(NEO_PAGE_VIDEO0, 60800u,
                        NEO_PAGE_GRAPHICS, 0x4000, 16000);
    g_blitValid = 1;                /* .bsc line 841 */
}

/* ------------------------------------------------------------------ */
/* Restore.Scenery.Band (lines 1726-1763)                               */
/* ------------------------------------------------------------------ */

/* With a valid cache, blit the pristine strip back over rows 190-239
 * unless a live explosion sits low enough to be wiped by the full-strip
 * copy; otherwise redraw the ground band, cities and base across the
 * clipped x range (the arcade has no hills and nothing below the
 * band). */
void scenery_restore_band(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    uint8_t useBlit = g_blitValid;
    int16_t gx1;
    int16_t gx2;
    uint8_t i;

    (void)y1;                       /* the .bsc blit path only uses y2    */

    if (useBlit && y2 >= 190) {
        /* Keep unrelated low explosions intact during a scenery restore. */
        for (i = 0; i < EXP_SLOTS; ++i) {
            if (g_explosions[i].alive && g_explosions[i].y >= 170) {
                useBlit = 0;
            }
        }
    }
    if (useBlit) {
        if (y2 >= 190) {
            scenery_blit_simple(NEO_PAGE_GRAPHICS, 0x4000,
                                NEO_PAGE_VIDEO0, 60800u, 16000);
        }
    } else {
        if (y2 >= 190) {
            gx1 = x1;
            if (gx1 < 0) {
                gx1 = 0;
            }
            gx2 = x2;
            if (gx2 > 319) {
                gx2 = 319;
            }
            if (gx1 <= gx2) {
                render_draw_ridge(gx1, gx2);    /* the band segment */
                if (y2 >= GROUND_Y) {
                    neoGfxColour(g_colorBg);
                    neoGfxSolid(1);
                    neoDrawRect(gx1, GROUND_Y + 6, gx2, 239);
                }
                for (i = 0; i < CITY_COUNT; ++i) {
                    if (g_cityX[i] + 13 >= gx1 && g_cityX[i] - 13 <= gx2) {
                        render_draw_city(i);
                    }
                }
                if (gx2 >= 144 && gx1 <= 179) {
                    render_draw_base(g_baseDamaged);
                }
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Bank header check (.bsc lines 76-85)                                 */
/* ------------------------------------------------------------------ */

/* With BLIT.ENABLE, copy the graphics-bank header into the descriptor
 * area and verify the bank leaves the cache strip ($90:$4000..$7FFF)
 * free: header byte 0 must be 1 and the bank's end must not exceed
 * $4000.  Prints and exits like the .bsc otherwise. */
void scenery_blit_header_check(void)
{
    uint32_t end256;

    if (g_blitEnabled == 0) {
        return;
    }
    memset(blitArea, 0, sizeof(blitArea));
    scenery_blit_simple(NEO_PAGE_GRAPHICS, 0, NEO_PAGE_CPU,
                        (uint16_t)blitArea, 4);
    /* .bsc: 256+(peek(1)+peek(2))*128+peek(3)*512. */
    end256 = 256u + ((uint32_t)blitArea[1] + blitArea[2]) * 128u +
             (uint32_t)blitArea[3] * 512u;
    if (blitArea[0] != 1 || end256 > 0x4000u) {
        printf("BLITTER: GRAPHICS MEMORY IN USE\n");
        exit(0);                    /* .bsc end */
    }
}
