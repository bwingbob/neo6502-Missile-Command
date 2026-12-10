/* sounds.h - Missile Command sound design (Atari-style enhancement). */

#ifndef SOUNDS_H
#define SOUNDS_H

#include "game.h"

void sounds_reset(void);        /* clear all channels (new game)      */
void sfx_enemy_fall(uint16_t durationCS);   /* enemy missile whistle */
void sfx_abm_launch(void);      /* ABM launch whoosh                  */
void sfx_fire_fail(void);       /* "tweet tweet": launch impossible   */
void sfx_detonation(void);      /* explosion (kill / ABM detonation)  */
void sfx_impact(void);          /* city or base destruction           */
void sfx_wave_start(void);      /* rising wave-start jingle           */
void sfx_game_over(void);       /* falling game-over jingle           */
void sfx_flyer_tick(uint8_t anyAlive, uint8_t smartBombAlive); /* jet/saucer warble (smart bomb has priority) */
void sfx_smart_bomb_tick(uint8_t anyAlive); /* smart bomb warble while alive */
void sfx_free_city(void);       /* bonus-city fanfare (between waves) */
void sfx_tally_abm(void);       /* end-of-wave ABM count blip */
void sfx_tally_city(void);      /* end-of-wave saved-city blip */
void sfx_low_ammo(void);        /* last-batch low-ammo warning */

#endif /* SOUNDS_H */
