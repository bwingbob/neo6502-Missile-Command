/*
 * input.c - mouse aim, held keys, fire/quit.
 *
 * Ported from missile_command.bsc:
 *   Read.Mouse     lines 857-882  (absolute aim on any mouse change)
 *   Move.Aim       lines 884-917  (default direct path; the 8.8 fractional
 *                                  variant was opt-in Stage 5 and was never
 *                                  accepted, so it is not ported)
 *   Poll.Fire      lines 919-953  (fire edge + buffered z/Z + ESC)
 *   Read.Movement  lines 955-966  (held HID keys)
 */

#include "input.h"
#include "render.h"
#include "entities.h"

/* .bsc Move.Aim (default path): pixels per cs scaled by aim.speed, capped
 * to 10 cs so a pause cannot produce a jump. */
static void move_aim(int16_t dx, int16_t dy)
{
    uint32_t now = neoGetTimer32();
    uint32_t ticks;

    if (now < g_lastMove) {
        /* Timer moved backwards (not expected); treat as zero elapsed. */
        ticks = 0;
    } else {
        ticks = now - g_lastMove;
    }
    if (ticks > 10) {
        ticks = 10;
    }
    g_lastMove = now;

    g_aim.x = (int16_t)(g_aim.x + dx * AIM_SPEED * (int16_t)ticks);
    g_aim.y = (int16_t)(g_aim.y + dy * AIM_SPEED * (int16_t)ticks);
    if (g_aim.x < AIM_MIN_X) {
        g_aim.x = AIM_MIN_X;
    }
    if (g_aim.x > AIM_MAX_X) {
        g_aim.x = AIM_MAX_X;
    }
    if (g_aim.y < AIM_MIN_Y) {
        g_aim.y = AIM_MIN_Y;
    }
    if (g_aim.y > AIM_MAX_Y) {
        g_aim.y = AIM_MAX_Y;
    }
}

/* .bsc Read.Mouse: absolute aiming; the -1 sentinel makes the first sample
 * count.  The aim is repainted immediately on a move. */
void input_read_mouse(void)
{
    uint16_t mx;
    uint16_t my;
    uint8_t buttons;
    uint8_t wheel;
    uint8_t moved;

    g_mousePress = 0;
    if (g_mousePresent == 0) {
        return;
    }
    neoMouseState(&mx, &my, &buttons, &wheel);
    if (buttons & 1) {
        g_mousePress = 1;
    }

    moved = 0;
    if ((int16_t)mx != g_mouseLastX) {
        moved = 1;
    }
    if ((int16_t)my != g_mouseLastY) {
        moved = 1;
    }
    if (moved) {
        g_aim.x = (int16_t)mx;
        g_aim.y = (int16_t)my;
        g_aim.rx = 0;
        g_aim.ry = 0;
        g_mouseLastX = (int16_t)mx;
        g_mouseLastY = (int16_t)my;
        if (g_aim.x < AIM_MIN_X) {
            g_aim.x = AIM_MIN_X;
        }
        if (g_aim.x > AIM_MAX_X) {
            g_aim.x = AIM_MAX_X;
        }
        if (g_aim.y < AIM_MIN_Y) {
            g_aim.y = AIM_MIN_Y;
        }
        if (g_aim.y > AIM_MAX_Y) {
            g_aim.y = AIM_MAX_Y;
        }
        render_draw_aim();
    }
}

/* .bsc Poll.Fire: refresh the mouse, detect the fire edge (Z key or mouse
 * button), then drain the keyboard queue.  A tap shorter than one frame is
 * still counted because the firmware queue holds it; a press seen by both
 * key() and the queue fires only once (max of edge and buffered count). */
void input_poll_fire(void)
{
    uint8_t c;
    uint8_t press;
    uint8_t edge;
    uint8_t fires;
    uint8_t queued;

    input_read_mouse();

    press = 0;
    if (neoKeyStatus(MC_KEY_FIRE) != 0) {
        press = 1;
    }
    if (g_mousePress == 1) {
        press = 1;
    }
    edge = 0;
    if (press == 1 && g_fireWas == 0) {
        edge = 1;
    }
    g_fireWas = press;

    fires = edge;
    queued = 0;
    while ((c = neoReadChar()) != 0) {
        if (c == 27) {
            g_quit = 1;             /* chr$(27) -> quit.game */
        }
        if (c == 'z' || c == 'Z') {
            queued += 1;
        }
    }
    if (queued > fires) {
        fires = queued;
    }
    if (fires > 3) {
        fires = 3;
    }

    while (fires > 0) {
        entities_fire_abm();
        fires -= 1;
    }
}

/* .bsc Read.Movement: held-key state beats emulated joypad axes; when both
 * keys of an axis are held, the later check wins (right/down). */
void input_read_movement(void)
{
    int16_t dx = 0;
    int16_t dy = 0;

    if (neoKeyStatus(MC_KEY_LEFT) != 0) {
        dx = -1;
    }
    if (neoKeyStatus(MC_KEY_RIGHT) != 0) {
        dx = 1;
    }
    if (neoKeyStatus(MC_KEY_UP) != 0) {
        dy = -1;
    }
    if (neoKeyStatus(MC_KEY_DOWN) != 0) {
        dy = 1;
    }
    move_aim(dx, dy);
}
