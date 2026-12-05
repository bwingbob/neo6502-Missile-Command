/* ui.h - title, wave intro/bonus, game over screens (Phases 3/8). */

#ifndef UI_H
#define UI_H

#include "game.h"

void ui_show_title(void);          /* .bsc Show.Title (Phase 8)      */
void ui_show_wave_intro(void);     /* .bsc Show.Wave.Intro           */
void ui_show_wave_bonus(uint16_t pts, uint8_t alive); /* Phase 8     */
/* .bsc Show.Game.Over (Phase 8), redesigned: asks PLAY AGAIN (Y/N)? -
 * y/Y replays (returns 1), n/N or ESC quits (returns 0); fire and
 * clicks are ignored. */
uint8_t ui_show_game_over(void);

#endif /* UI_H */
