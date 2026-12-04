/* scenery.h - blit cache capture/patch and Restore.Scenery.Band (Phase 7). */

#ifndef SCENERY_H
#define SCENERY_H

#include "game.h"

/* .bsc Blit.Cache.Patch(x): refresh the cached scenery strip after the
 * city/base region starting at x was repainted.  Stub until Phase 7. */
void scenery_patch_city(int16_t x);

/* .bsc Restore.Scenery.Band(x1,y1,x2,y2). Stub until Phase 7. */
void scenery_restore_band(int16_t x1, int16_t y1, int16_t x2, int16_t y2);

#endif /* SCENERY_H */
