/* input.h - mouse aim, held keys, fire/quit (Phase 4). */

#ifndef INPUT_H
#define INPUT_H

#include "game.h"

void input_poll_fire(void);
void input_read_movement(void);
void input_read_mouse(void);

#endif /* INPUT_H */
