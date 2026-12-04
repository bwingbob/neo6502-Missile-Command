/* entities.c - enemy/ABM/explosion simulation (Phase 5, port-to-c-plan.md). */

#include "entities.h"

Enemy      g_enemies[MAX_ENEMIES];
Abm        g_abms[ABM_SLOTS];
Explosion  g_explosions[EXP_SLOTS];
