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

#endif /* SOUNDS_H */
