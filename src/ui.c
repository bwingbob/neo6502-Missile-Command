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
#include "sounds.h"
#include "input.h"

/* Centered console text: the console is 53 columns wide, so each row is
 * positioned at (53 - text length) / 2 rather than fixed coordinates
 * (fixed columns tuned for a 40-column layout drifted off centre). */
#define CONSOLE_COLS 53

static void center_row(uint8_t y, const char *text)
{
    uint8_t len = 0;

    while (text[len] != 0) {
        len += 1;
    }
    if (len > CONSOLE_COLS) {
        len = CONSOLE_COLS;
    }
    neoSetCursor((uint8_t)((CONSOLE_COLS - len) / 2), y);
    printf("%s", text);
}

/* Pause for n centiseconds (the tally loops pace with the timer). */
static void wait_cs(uint16_t cs)
{
    uint32_t until = neoGetTimer32() + cs;

    while (neoGetTimer32() < until) {
    }
}

/* .bsc Show.Title (lines 665-701): the attract screen; fire or click
 * starts the game, ESC quits the program, movement keys aim. */
void ui_show_title(void)
{
    uint8_t c;
    uint8_t press;
    uint32_t t;
    char buf[40];

    neoCls();
    neoSetTextColour(7, 0);
    render_draw_background();
    for (;;) {
        center_row(6, "MISSILE COMMAND");
        center_row(8, "Based on the ATARI 8bit version.");
        center_row(11, "ARROWS OR MOUSE MOVE");
        center_row(12, "Z OR CLICK FIRES");
        sprintf(buf, "HIGH SCORE %ld", (long)g_highscore);
        center_row(15, buf);
        center_row(18, "PRESS Z OR CLICK");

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
    char buf[24];

    neoSpriteHide(0);   /* hide crosshair during intro (neoCls keeps sprites) */
    neoSetTextColour(text, g_colorBg);
    neoCls();
    neoSetTextColour(text, g_colorBg);
    render_draw_background();
    sprintf(buf, "WAVE %u", (unsigned)g_wave);
    center_row(10, buf);
    sprintf(buf, "MULTIPLIER X%u", (unsigned)g_multiplier);
    center_row(12, buf);
    while (neoGetTimer32() < t) {
        /* .bsc wait 3 loop; nothing else runs during the intro. */
    }
}

/* End-of-wave award tally, mirroring the original 8-bit sequence
 * (reference capture gfx_src/atari000.wav 28.6-29.5s; dedicated blip
 * samples in gfx_src/samples/abmcount.wav and citycount.wav): each
 * unused ABM is counted onto the screen one at a time (blip each, 0.1s
 * spacing), then each saved city is placed one at a time (blip each,
 * 0.3s spacing), then the bonus and score totals appear.  Icons are
 * drawn with the wave's ABM/city scheme colours. */
static void draw_abm_icon(int16_t x, int16_t y)
{
    neoGfxColour(g_colorAbm);
    neoGfxSolid(1);
    neoDrawRect(x, y + 3, x + 2, y + 8);    /* body */
    neoDrawRect(x + 1, y, x + 1, y + 2);    /* tip  */
}

static void draw_city_icon(int16_t x, int16_t y)
{
    neoGfxColour(g_colorCity);
    neoGfxSolid(1);
    neoDrawRect(x, y + 8, x + 13, y + 9);   /* roof mass  */
    neoDrawRect(x + 1, y + 4, x + 2, y + 7);
    neoDrawRect(x + 5, y, x + 6, y + 7);    /* tall tower */
    neoDrawRect(x + 9, y + 6, x + 10, y + 7);
}

/* .bsc Show.Wave.Bonus (lines 719-735), redesigned as the animated
 * award tally (see the block comment above). */
void ui_show_wave_bonus(uint16_t pts, uint8_t alive)
{
    uint8_t text = render_text_colour();
    uint8_t abms = (uint8_t)(g_ammoBase + g_ammoReserve);
    uint8_t k;
    int16_t x0;
    char buf[32];

    neoSpriteHide(0);   /* hide crosshair during bonus screen */
    neoSetTextColour(text, g_colorBg);
    neoCls();
    neoSetTextColour(text, g_colorBg);
    render_draw_background();
    sprintf(buf, "WAVE %u CLEARED", (unsigned)g_wave);
    center_row(8, buf);

    /* 1. Unused ABMs: one icon per 10 cs, blip each (reference 0.1s). */
    center_row(11, "UNUSED ABMS");
    x0 = (int16_t)(160 - (int16_t)abms * 4);
    for (k = 0; k < abms; ++k) {
        draw_abm_icon((int16_t)(x0 + k * 8), 102);
        sfx_tally_abm();
        wait_cs(10);
    }

    /* Breather between the ABM and city groups (reference ~0.3s). */
    wait_cs(30);

    /* 2. Saved cities: one icon per 30 cs, blip each (reference 0.3s). */
    center_row(15, "SAVED CITIES");
    x0 = (int16_t)(160 - (int16_t)alive * 12);
    for (k = 0; k < alive; ++k) {
        draw_city_icon((int16_t)(x0 + k * 24), 136);
        sfx_tally_city();
        wait_cs(30);
    }

    /* 3. Totals. */
    sprintf(buf, "BONUS %u", (unsigned)pts);
    center_row(20, buf);
    sprintf(buf, "SCORE %ld", (long)g_score);
    center_row(22, buf);
    wait_cs(90);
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
    char buf[40];

    neoSpriteHide(0);   /* hide crosshair during game-over screen */
    neoSetTextColour(text, g_colorBg);
    neoCls();
    neoSetTextColour(text, g_colorBg);
    render_draw_background();
    for (;;) {
        center_row(9, "GAME OVER");
        sprintf(buf, "FINAL SCORE %ld", (long)g_score);
        center_row(12, buf);
        sprintf(buf, "HIGH SCORE %ld", (long)g_highscore);
        center_row(14, buf);
        center_row(17, "PLAY AGAIN (Y/N)?");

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
