/* ui.h - title, wave intro/bonus, game over screens (Phases 3/8). */

#ifndef UI_H
#define UI_H

#include "game.h"

void ui_show_title(void);          /* .bsc Show.Title (Phase 8)      */
void ui_show_wave_intro(void);     /* .bsc Show.Wave.Intro           */
void ui_show_wave_bonus(uint16_t pts, uint8_t alive); /* Phase 8     */
/* .bsc Show.Game.Over (Phase 8), extended: fire or click REPLAYS
 * (the default action, returns 1); ESC quits the program (returns 0). */
uint8_t ui_show_game_over(void);

#endif /* UI_H */
