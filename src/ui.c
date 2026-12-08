/* ui.c - title, wave intro/bonus, game over screens.
 *
 * Ports from missile_command.bsc:
 *   Show.Title      lines 665-701  (level-triggered fire exit, one queued
 *                                  key per pass, ESC sets quit)
 *   Show.Wave.Intro lines 703-717
 *   Show.Wave.Bonus lines 719-735
 *   Show.Game.Over  lines 737-758  (redesigned: PLAY AGAIN (Y/N)?, clicks
 *                                  ignored)
 */

#include <stdio.h>

#include "ui.h"
#include "render.h"
#include "input.h"

/* .bsc Show.Title (lines 665-701): the attract screen; fire or click
 * starts the game, ESC quits the program, movement keys aim. */
void ui_show_title(void)
{
    uint8_t c;
    uint8_t press;
    uint32_t t;

    neoCls();
    neoSetTextColour(7, 0);
    render_draw_background();
    for (;;) {
        neoSetCursor(19, 6);
        printf("MISSILE COMMAND");
        neoSetCursor(11, 8);
        printf("Based on the ATARI 8bit version.");
        neoSetCursor(16, 11);
        printf("ARROWS OR MOUSE MOVE");
        neoSetCursor(18, 12);
        printf("Z OR CLICK FIRES");
        neoSetCursor(18, 15);
        printf("HIGH SCORE %ld", (long)g_highscore);
        neoSetCursor(18, 18);
        printf("PRESS Z OR CLICK");

        neoSpriteSet(0, g_aim.x, g_aim.y, 0, 0, NEO_ANCHOR_C);
        input_read_mouse();
        press = 0;
        if (neoKeyStatus(MC_KEY_FIRE) != 0) {
            press = 1;
        }
        if (g_mousePress == 1) {
            press = 1;
        }
        if (press) {
            return;
        }
        c = neoReadChar();          /* one queued key per pass (.bsc) */
        if (c == 27) {
            g_quit = 1;             /* chr$(27) -> quit.game */
            return;
        }
        input_read_movement();      /* .bsc: keys -> Move.Aim */
        t = neoGetTimer32() + 3;    /* .bsc wait 3 */
        while (neoGetTimer32() < t) {
        }
    }
}

/* .bsc Show.Wave.Intro (lines 703-717): background + WAVE text for 140 cs. */
void ui_show_wave_intro(void)
{
    uint32_t t = neoGetTimer32() + 140;
    uint8_t text = render_text_colour();

    neoSpriteHide(0);   /* hide crosshair during intro (neoCls keeps sprites) */
    neoSetTextColour(text, g_colorBg);
    neoCls();
    neoSetTextColour(text, g_colorBg);
    render_draw_background();
    neoSetCursor(21, 10);
    printf("WAVE %u", (unsigned)g_wave);
    neoSetCursor(18, 12);
    printf("MULTIPLIER X%u", (unsigned)g_multiplier);
    while (neoGetTimer32() < t) {
        /* .bsc wait 3 loop; nothing else runs during the intro. */
    }
}

/* .bsc Show.Wave.Bonus (lines 719-735): the wave-clear summary for 180 cs. */
void ui_show_wave_bonus(uint16_t pts, uint8_t alive)
{
    uint32_t t = neoGetTimer32() + 180;
    uint8_t text = render_text_colour();

    neoSpriteHide(0);   /* hide crosshair during bonus screen */
    neoSetTextColour(text, g_colorBg);
    neoCls();
    neoSetTextColour(text, g_colorBg);
    render_draw_background();
    neoSetCursor(18, 9);
    printf("WAVE %u CLEARED", (unsigned)g_wave);
    neoSetCursor(15, 11);
    printf("CITIES SAVED %u", (unsigned)alive);
    neoSetCursor(17, 13);
    printf("BONUS %u", (unsigned)pts);
    neoSetCursor(18, 15);
    printf("SCORE %ld", (long)g_score);
    while (neoGetTimer32() < t) {
    }
}

/* .bsc Show.Game.Over (lines 737-758), redesigned after playtest: the
 * screen asks "PLAY AGAIN (Y/N)?" and reads the answer from the
 * keyboard queue.  Y or y REPLAYS a fresh game (returns 1); N, n or
 * ESC quits the program (returns 0).  Fire and mouse clicks are
 * deliberately ignored - a click at the end of a game restarted too
 * easily.  The .bsc ended the program either way; the replay loop
 * lives in main.c. */
uint8_t ui_show_game_over(void)
{
    uint8_t c;
    uint32_t t;
    uint8_t text = render_text_colour();

    neoSpriteHide(0);   /* hide crosshair during game-over screen */
    neoSetTextColour(text, g_colorBg);
    neoCls();
    neoSetTextColour(text, g_colorBg);
    render_draw_background();
    for (;;) {
        neoSetCursor(18, 9);
        printf("GAME OVER");
        neoSetCursor(15, 12);
        printf("FINAL SCORE %ld", (long)g_score);
        neoSetCursor(15, 14);
        printf("HIGH SCORE %ld", (long)g_highscore);
        neoSetCursor(18, 17);
        printf("PLAY AGAIN (Y/N)?");

        input_read_mouse();         /* keep mouse state fresh; a click
                                     * is NOT an answer here          */
        c = neoReadChar();
        if (c == 'y' || c == 'Y') {
            return 1;               /* replay */
        }
        if (c == 'n' || c == 'N' || c == 27) {
            return 0;               /* quit */
        }
        t = neoGetTimer32() + 3;
        while (neoGetTimer32() < t) {
        }
    }
}
