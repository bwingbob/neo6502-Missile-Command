/* scenery.h - blitter scenery cache (Phase 7). */

#ifndef SCENERY_H
#define SCENERY_H

#include "game.h"

/* .bsc Blit.Cache.Patch(x): refresh the cached scenery strip after the
 * city/base region starting at x was repainted (complex blit, video ->
 * cache).  No-op without a valid cache. */
void scenery_patch_city(int16_t x);

/* .bsc Restore.Scenery.Band(x1,y1,x2,y2). */
void scenery_restore_band(int16_t x1, int16_t y1, int16_t x2, int16_t y2);

/* .bsc lines 76-85: with BLIT.ENABLE, copy the graphics-bank header and
 * verify the bank leaves room for the cache strip ($90:$4000..$7FFF).
 * Prints and exits like the .bsc when the bank is too large. */
void scenery_blit_header_check(void);

/* .bsc Begin.Playfield line 840: capture the pristine scenery strip
 * (rows 190-239) from video RAM into the cache at $90:$4000. */
void scenery_capture(void);

#endif /* SCENERY_H */
