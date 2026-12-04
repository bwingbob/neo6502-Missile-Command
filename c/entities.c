/* entities.c - enemy/ABM/explosion simulation (Phase 5, port-to-c-plan.md). */

#include "entities.h"

Enemy      g_enemies[MAX_ENEMIES];
Abm        g_abms[ABM_SLOTS];
Explosion  g_explosions[EXP_SLOTS];

/* Phase 5 fills these passes.  Each pass may bail early when the shared
 * simulation deadline (g_sim.end, set per pass by the main loop as .bsc
 * lines 264/272/280 do) has passed. */
void entities_update_explosions(void) { }
void entities_update_abms(void)       { }
void entities_update_enemies(void)    { }
