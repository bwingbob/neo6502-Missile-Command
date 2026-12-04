/* collide.h - explosion-centric enemy collision kernel (Phase 5). */

#ifndef COLLIDE_H
#define COLLIDE_H

#include "game.h"

/* Update-side hit test used by explosions each tick: X-range reject, then
 * squared distance; skips ground-level explosions (arcade pattern, accepted
 * in .bsc as Explosion.Hit.Enemies).  Returns the enemy slot hit or -1. */
int16_t collide_explosion_hit(uint8_t explosionSlot);

#endif /* COLLIDE_H */
