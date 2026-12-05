/* scenery.c - blitter scenery cache (Phase 7) and the .bsc BASIC restore
 * fallback (Restore.Scenery.Band, lines 1726-1763), which Phase 5a's trail
 * clearing already needs. */

#include "scenery.h"
#include "render.h"
#include "entities.h"

void scenery_patch_city(int16_t x)
{
    (void)x;
    /* Phase 7: port .bsc Blit.Cache.Patch (lines 1698-1725). */
}

/* .bsc Restore.Scenery.Band: with a valid cache, blit the pristine strip
 * back over rows 190-239 unless a live explosion sits low enough to be
 * wiped by the full-strip copy; otherwise redraw ridge, ground, cities
 * and base across the clipped x range. */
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
            neoBlitSimple(NEO_PAGE_GRAPHICS, 0x4000,
                          NEO_PAGE_VIDEO0, 60800u, 16000);
            while (neoBlitterBusy() != 0) {
                /* DMA completion (BASIC Blit.Wait). */
            }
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
                render_draw_ridge(gx1, gx2);
                if (y2 >= GROUND_Y) {
                    neoGfxColour(4);
                    neoGfxSolid(1);
                    neoDrawRect(gx1, GROUND_Y, gx2, 239);
                    neoGfxColour(11);
                    neoGfxSolid(0);
                    neoDrawLine(gx1, GROUND_Y, gx2, GROUND_Y);
                }
                for (i = 0; i < CITY_COUNT; ++i) {
                    if (g_cityX[i] + 8 >= gx1 && g_cityX[i] - 8 <= gx2) {
                        render_draw_city(i);
                    }
                }
                if (gx2 >= 152 && gx1 <= 168) {
                    render_draw_base(g_baseDamaged);
                }
            }
        }
    }
}

