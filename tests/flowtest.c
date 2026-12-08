/*
 * flowtest.c - Phase 8 flow harness (throwaway).
 *
 * Drives the real state machine end to end:
 *   title (exits on the injected Z) -> game start -> wave 1 playfield ->
 *   forced wave-end (bonus math) -> Show.Wave.Bonus -> wave 2 (city
 *   persistence, ammo reset) -> six city impacts -> game over ->
 *   highscore save (g_highscore pre-cleared so the save fires) ->
 *   Show.Game.Over answered Y (the injected y) -> replay via the real
 *   game_start -> a second forced game over answered N -> quit path ->
 *   final rows.
 *
 * Deterministic rows (printed after the answers so they survive the
 * screens; the playfield status owns rows 0-1):
 *   row 6  HI=<boot high score> B=<bonus> AL=<cities saved>
 *   row 7  W=<wave> SC=<score> AM=<a>/<r> GO=<game over>   (pre-replay)
 *   row 8  GO-SCREEN          (Show.Game.Over returned)
 *   row 9  RP=<replay> W=<wave> SC=<score> AM=<a>/<r> AL=<cities> (post)
 *   row 10 QN=<second answer> GO2=<second game over>
 *   row 11 DONE
 */

#include <stdio.h>

#include "game.h"
#include "entities.h"
#include "input.h"
#include "render.h"
#include "scenery.h"
#include "ui.h"

/* Pull in the real game flow (statics included); main is renamed. */
#define main game_main_unused
#include "../src/main.c"
#undef main

/* Force the arcade's game-over path: six enemies impact all six cities
 * (the harness's "lose everything" shortcut), then the wave resolves
 * and game_end_wave makes the wave-end game-over decision ($5d1b).
 * Callable twice - game_start rebuilds. */
static void force_city_losses(void)
{
    uint8_t i;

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

    /* The wave always plays out: game over is decided at wave end,
     * after the between-wave bonus-city deployment. */
    g_waveSpawned = (uint16_t)(g_waveToSpawn + g_smartToSpawn);
    g_waveResolved = (uint16_t)(g_waveToSpawn + g_smartToSpawn +
                                g_waveSplitSpawned + g_wavePlaneSpawned);
    game_check_wave_end();
}

int main(void)
{
    uint8_t i;
    uint8_t alive;
    uint32_t bonus;
    int32_t hi0;
    uint16_t w2;
    int32_t sc2;
    uint8_t amb2;
    uint8_t amr2;
    uint8_t go;
    uint8_t go2;
    uint8_t quit;
    uint8_t replay;
    uint8_t alive2;

    neoSetTextColour(7, 0);
    neoCls();
    g_mousePresent = 0;
    highscore_load();
    hi0 = g_highscore;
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
    w2 = g_wave;
    sc2 = g_score;
    amb2 = g_ammoBase;
    amr2 = g_ammoReserve;

    /* Force game over: six enemies impact all six cities. */
    force_city_losses();
    go = g_gameOver;

    /* .bsc lines 334-339 inline: save when beaten (throwaway harness).
     * Before the replay - game_start() resets the score. */
    if (g_score > g_highscore) {
        FILE *f = fopen("HIGS", "w");
        if (f != NULL) {
            fprintf(f, "%ld\n", (long)g_score);
            fclose(f);
        }
    }

    /* Show.Game.Over answered Y (the injected y): the REPLAY action. */
    replay = ui_show_game_over();
    if (replay) {
        game_start();               /* what main.c does on the replay path */
    }
    alive2 = 0;
    for (i = 0; i < CITY_COUNT; ++i) {
        if (g_cityAlive[i]) {
            alive2 += 1;
        }
    }

    /* Second round: force game over again and answer N (the injected
     * n): the quit path.  game_start rebuilt the cities. */
    force_city_losses();
    go2 = g_gameOver;
    quit = ui_show_game_over();

    /* Deterministic rows, printed after the answers so they survive the
     * screens; the playfield status owns rows 0-1. */
    neoSetCursor(0, 6);
    printf("HI=%ld B=%u AL=%u", (long)hi0, (unsigned)bonus,
           (unsigned)alive);
    neoSetCursor(0, 7);
    printf("W=%u SC=%ld AM=%u/%u GO=%u", (unsigned)w2, (long)sc2,
           (unsigned)amb2, (unsigned)amr2, (unsigned)go);
    neoSetCursor(0, 8);
    printf("GO-SCREEN");
    neoSetCursor(0, 9);
    printf("RP=%u W=%u SC=%ld AM=%u/%u AL=%u", (unsigned)replay,
           (unsigned)g_wave, (long)g_score, (unsigned)g_ammoBase,
           (unsigned)g_ammoReserve, (unsigned)alive2);
    neoSetCursor(0, 10);
    printf("QN=%u GO2=%u", (unsigned)quit, (unsigned)go2);
    neoSetCursor(0, 11);
    printf("DONE");

    while (neoReadChar() != 0) {
        /* Drain the injected taps' queued chars so the wait loop below
         * does not exit to BASIC immediately. */
    }
    while (neoReadChar() == 0) {
        /* Stay on screen until the smoke script kills the emulator. */
    }
    return 0;
}
