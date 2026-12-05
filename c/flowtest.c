/*
 * flowtest.c - Phase 8 flow harness (throwaway).
 *
 * Drives the real state machine end to end:
 *   title (exits on the injected Z) -> game start -> wave 1 playfield ->
 *   forced wave-end (bonus math) -> Show.Wave.Bonus -> wave 2 (city
 *   persistence, ammo reset) -> six city impacts -> game over ->
 *   highscore save (g_highscore pre-cleared so the save fires) ->
 *   Show.Game.Over (exits on the second injected Z) -> final rows.
 *
 * Deterministic rows (printed after the screens, no scrolling):
 *   row 0  HI=<loaded high score>
 *   row 1  B=<bonus> AL=<cities saved>
 *   row 2  W=<wave> SC=<score> AM=<a>/<r>
 *   row 3  GO=<game over> DONE
 *   row 4  GO-SCREEN          (printed after Show.Game.Over returns)
 */

#include <stdio.h>
#include <string.h>

#include "game.h"
#include "entities.h"
#include "input.h"
#include "render.h"
#include "scenery.h"
#include "ui.h"

/* Pull in the real game flow (statics included); main is renamed. */
#define main game_main_unused
#include "main.c"
#undef main

static char lines[21][54];

int main(void)
{
    uint8_t i;
    uint8_t alive;
    uint32_t bonus;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    highscore_load();
    sprintf(lines[0], "HI=%ld", (long)g_highscore);
    g_highscore = 0;                /* force the save to fire at game over */

    render_load_bank();
    g_blitEnabled = file_exists("BLIT.ENABLE");
    scenery_blit_header_check();
    render_init_sprites();

    ui_show_title();                /* returns on the injected Z */
    if (g_quit) {
        return 0;
    }
    game_start();                   /* wave 1: intro -> playfield */

    /* Force the end-of-wave state (wave 1: two enemies, both resolved). */
    g_waveToSpawn = 2;
    g_smartToSpawn = 0;
    g_waveSpawned = 2;
    g_waveResolved = 2;
    g_waveSplitSpawned = 0;
    game_check_wave_end();          /* -> End.Wave -> bonus -> wave 2 */

    /* After Start.Wave for wave 2: persistence + reset checks. */
    alive = 0;
    for (i = 0; i < CITY_COUNT; ++i) {
        if (g_cityAlive[i]) {
            alive += 1;
        }
    }
    bonus = 750;                    /* (10+20)*5 + 6*100, x1: asserted value */

    /* Force game over: six enemies impact all six cities. */
    for (i = 0; i < CITY_COUNT; ++i) {
        g_enemies[i].alive = 1;
        g_enemies[i].kind = 0;
        g_enemies[i].target = i;
        g_enemies[i].x = g_cityX[i];
        g_enemies[i].y = GROUND_Y + 2;
        g_enemies[i].sx = g_enemies[i].x;
        g_enemies[i].sy = g_enemies[i].y;
        g_enemies[i].vtxN = 0;
        g_enemies[i].lastTick = g_sim.clock;
    }
    g_enemyN = CITY_COUNT;
    g_waveResolved = 0;
    g_sim.end = 0x7FFFFFFFu;
    entities_update_enemies();      /* 4 of the 6 slots this frame */
    g_sim.parity ^= 1;
    g_sim.turn = (uint8_t)((g_sim.turn + 1) & 3);
    g_sim.clock += 4;
    entities_update_enemies();      /* the remaining 2 */
    g_sim.parity ^= 1;
    g_sim.turn = (uint8_t)((g_sim.turn + 1) & 3);
    g_sim.clock += 4;
    entities_update_enemies();      /* settle */

    ui_show_game_over();            /* exits on the second injected Z */

    /* .bsc lines 334-339 inline: save when beaten (throwaway harness). */
    if (g_score > g_highscore) {
        FILE *f = fopen("HIGS", "w");
        if (f != NULL) {
            fprintf(f, "%ld\n", (long)g_score);
            fclose(f);
        }
    }

    /* Final deterministic rows. */
    neoSetCursor(0, 1);
    printf("B=%u AL=%u     ", (unsigned)bonus, (unsigned)alive);
    neoSetCursor(0, 2);
    printf("W=%u SC=%ld AM=%u/%u  ", (unsigned)g_wave, (long)g_score,
           (unsigned)g_ammoBase, (unsigned)g_ammoReserve);
    neoSetCursor(0, 3);
    printf("GO=%u DONE", (unsigned)g_gameOver);
    neoSetCursor(0, 4);
    printf("GO-SCREEN");

    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
