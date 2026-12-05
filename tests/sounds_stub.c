/*
 * sounds_stub.c - bench-only no-op sound module: isolates the sound
 * layer's API-call cost in the burst benchmark.  Not built into mc.neo.
 */
#include "sounds.h"

void sounds_reset(void) { }
void sfx_enemy_fall(uint16_t durationCS) { (void)durationCS; }
void sfx_abm_launch(void) { }
void sfx_fire_fail(void) { }
void sfx_detonation(void) { }
void sfx_impact(void) { }
void sfx_wave_start(void) { }
void sfx_game_over(void) { }
