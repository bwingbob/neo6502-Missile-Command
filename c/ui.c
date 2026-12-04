/* ui.c - title, wave intro/bonus, game over screens (Phases 3/8). */

#include <stdio.h>

#include "ui.h"
#include "render.h"

void ui_show_title(void)
{
    /* Phase 8: port .bsc Show.Title (lines 665-701).  The C port's Phase 3
     * runs the playfield directly behind a short banner. */
}

/* .bsc Show.Wave.Intro (lines 703-717): background + WAVE text for 140 cs. */
void ui_show_wave_intro(void)
{
    uint32_t t = neoGetTimer32() + 140;

    neoCls();
    neoSetTextColour(7, 0);
    render_draw_background();
    neoSetCursor(21, 10);
    printf("WAVE %u", (unsigned)g_wave);
    neoSetCursor(18, 12);
    printf("MULTIPLIER X%u", (unsigned)g_multiplier);
    while (neoGetTimer32() < t) {
        /* .bsc wait 3 loop; nothing else runs during the intro. */
    }
}

void ui_show_wave_bonus(uint16_t pts, uint8_t alive)
{
    (void)pts; (void)alive;
    /* Phase 8: port .bsc Show.Wave.Bonus (lines 719-735). */
}

void ui_show_game_over(void)
{
    /* Phase 8: port .bsc Show.Game.Over (lines 737-758). */
}
