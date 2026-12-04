/* input.c - mouse aim, held keys, fire/quit (Phase 4, port-to-c-plan.md). */

#include "input.h"

/*
 * Phase 2: only the ESC quit path of .bsc Poll.Fire (lines 938-944) is
 * live.  The full body - mouse refresh, fire key + mouse-button edge
 * detection, buffered z/Z counting, Fire.ABM dispatch - arrives in
 * Phase 4.  The queue is drained on every poll exactly as .bsc does, so a
 * tap between polls is never lost.
 */
void input_poll_fire(void)
{
    uint8_t c;

    while ((c = neoReadChar()) != 0) {
        if (c == 27) {
            g_quit = 1;         /* chr$(27) -> quit.game = true */
        }
        /* 'z'/'Z' fire counting lands here in Phase 4. */
    }
}

/* Phase 4: port .bsc Read.Movement (held HID keys -> Move.Aim). */
void input_read_movement(void) { }

/* Phase 4: port .bsc Read.Mouse (absolute aim, -1 sentinel first sample). */
void input_read_mouse(void) { }
