/*
 * main.c - Missile Command C port: static scene (Phase 3).
 *
 * Build with build.sh (Linux/WSL) or build.ps1 (Windows + WSL).  Run with:
 *   neo mc.neo keys
 *
 * Boot flow and the main loop are ported from missile_command.bsc:
 *   lines 17-30   ink, gload, mouse probe
 *   lines 73-80   blitter cache on by default (BLIT.DISABLE opts out)
 *   lines 197-208 Init.Sprites, Show.Title (stub), Start.Game
 *   lines 210-321 the main loop (Phase 2)
 *
 * MC_DEBUG builds print pixel probes after the playfield is drawn: values
 * computed from the .bsc draw statements, asserted by the scripted smoke
 * check.  MC_PROFILE builds add frame timing flushed to PROFILE.DAT.
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "game.h"
#include "entities.h"
#include "input.h"
#include "render.h"
#include "scenery.h"
#include "ui.h"
#include "sounds.h"

/* ------------------------------------------------------------------ */
/* MC_PROFILE instrumentation (.bsc profile.* globals + Flush.Profile)  */
/* ------------------------------------------------------------------ */

#ifdef MC_PROFILE

typedef struct {
    uint32_t frameCs;
    uint32_t frameCount;
    uint32_t expCs;
    uint32_t expCount;
    uint32_t abmCs;
    uint32_t abmCount;
    uint32_t enemyCs;
    uint32_t enemyCount;
    uint32_t drawCs;
    uint32_t drawCount;
    uint32_t nextFlush;
} Profile;

static Profile g_prof;

static void profile_flush(void)
{
    FILE *f = fopen("PROFILE.DAT", "w");
    if (f != NULL) {
        fprintf(f, "PROFILE.V1\n");
        fprintf(f, "FRAME.CS %lu\n", (unsigned long)g_prof.frameCs);
        fprintf(f, "FRAME.COUNT %lu\n", (unsigned long)g_prof.frameCount);
        fprintf(f, "EXP.CS %lu\n", (unsigned long)g_prof.expCs);
        fprintf(f, "EXP.COUNT %lu\n", (unsigned long)g_prof.expCount);
        fprintf(f, "ABM.CS %lu\n", (unsigned long)g_prof.abmCs);
        fprintf(f, "ABM.COUNT %lu\n", (unsigned long)g_prof.abmCount);
        fprintf(f, "ENEMY.CS %lu\n", (unsigned long)g_prof.enemyCs);
        fprintf(f, "ENEMY.COUNT %lu\n", (unsigned long)g_prof.enemyCount);
        fprintf(f, "DRAW.CS %lu\n", (unsigned long)g_prof.drawCs);
        fprintf(f, "DRAW.COUNT %lu\n", (unsigned long)g_prof.drawCount);
        fprintf(f, "OVERLOAD.COUNT %u\n", (unsigned)g_overloadCount);
        fclose(f);
    }
    g_overloadCount = 0;            /* .bsc resets it each flush */
    g_prof.frameCs = 0;
    g_prof.frameCount = 0;
    g_prof.expCs = 0;
    g_prof.expCount = 0;
    g_prof.abmCs = 0;
    g_prof.abmCount = 0;
    g_prof.enemyCs = 0;
    g_prof.enemyCount = 0;
    g_prof.drawCs = 0;
    g_prof.drawCount = 0;
}

#define PROF_SPAN(var, t0) g_prof.var += neoGetTimer32() - (t0)

#endif /* MC_PROFILE */

/* cc65 has no access(); probe with fopen (skill runtime.md). */
static uint8_t file_exists(const char *name)
{
    FILE *f = fopen(name, "r");
    if (f == NULL) {
        return 0;
    }
    fclose(f);
    return 1;
}

/* Storage probe for the distribution layout.  The dist zip unpacks the
 * sprite bank into the msl-cmd/ subfolder of the storage root (so it
 * cannot collide with another game's graphics.gfx), while the emulator
 * repo layout keeps graphics.gfx at the storage root.  When the root
 * has no bank but msl-cmd/ does, chdir into the subfolder: the
 * firmware supports chdir (skill runtime.md), and afterwards the bank,
 * HIGS and BLIT.ENABLE all resolve inside the subfolder - on real
 * hardware and in the emulator alike - keeping the game's data
 * self-contained.  A root-level bank (emulator/repo layout) wins. */
static void storage_probe(void)
{
    if (file_exists("graphics.gfx") == 0 &&
        file_exists("msl-cmd/graphics.gfx") != 0) {
        if (chdir("msl-cmd") != 0) {
            printf("CHDIR ERR\n");
        }
    }
}

/* ------------------------------------------------------------------ */
/* Game flow (.bsc Start.Game / Start.Wave; wave-end arrives Phase 8)   */
/* ------------------------------------------------------------------ */

static void game_start_wave(void)
{
    uint8_t i;
    uint8_t m;

    /* .bsc lines 777-788. */
    m = (uint8_t)((g_wave + 1) / 2);
    if (m > 6) {
        m = 6;
    }
    g_multiplier = m;
    g_ammoBase = AMMO_BASE;
    g_ammoReserve = AMMO_RESERVE;
    g_aim.x = 160;
    g_aim.y = 110;
    g_aim.rx = 0;
    g_aim.ry = 0;
    g_baseHitTimer = 0;
    g_sim.last = neoGetTimer32();
    g_expRoundSet = 0;

    /* .bsc lines 790-795: cities persist between waves. */
    if (g_cityStartNewGame) {
        for (i = 0; i < CITY_COUNT; ++i) {
            g_cityAlive[i] = 1;
        }
        g_cityStartNewGame = 0;
    }

    /* .bsc lines 796-813: park every slot (zones are not ported; the C
     * port scans slots linearly). */
    for (i = 0; i < MAX_ENEMIES; ++i) {
        g_enemies[i].alive = 0;
        g_enemies[i].sx = -999;
        g_enemies[i].sy = -999;
        g_enemies[i].vtxN = 0;
        g_enemies[i].drawnX = -999;
        g_enemies[i].drawnY = -999;
        g_enemies[i].drawnImg = -1;
        g_enemies[i].dodgeDir = 0;
        neoSpriteHide((uint8_t)(3 + i));    /* smart-missile head sprite */
    }
    g_enemyN = 0;
    for (i = 0; i < ABM_SLOTS; ++i) {
        g_abms[i].alive = 0;
        g_abms[i].drawnX = -999;
        g_abms[i].drawnY = -999;
        g_abms[i].drawnImg = -1;
    }
    g_abmActive = 0;
    g_expActive = 0;
    for (i = 0; i < EXP_SLOTS; ++i) {
        g_explosions[i].alive = 0;
        g_explosions[i].drawn = -1;
    }

    /* .bsc lines 815-826: wave budgets and spawn pacing. */
    g_waveToSpawn = (uint16_t)(5 + g_wave * 2);
    if (g_waveToSpawn > 24) {
        g_waveToSpawn = 24;
    }
    g_smartToSpawn = 0;
    if (g_wave >= 7) {
        g_smartToSpawn = (uint16_t)((g_wave - 5) / 2);
        if (g_smartToSpawn > 5) {
            g_smartToSpawn = 5;
        }
    }
    g_waveSpawned = 0;
    g_icbmSpawned = 0;
    g_smartSpawned = 0;
    g_waveResolved = 0;
    g_waveSplitSpawned = 0;
    g_waveMirvSplit = 0;
    g_citiesDestroyedWave = 0;      /* arcade cities_destroyed          */
    g_fullSpeed = 0;                /* arcade clears full_speed_flag    */

    /* Flyers: each wave from wave 2 can schedule a jet and a saucer
     * (random chance, random in-wave arrival time).  Also clears any
     * flyer left over from the previous wave. */
    entities_flyers_schedule();

    sfx_wave_start();               /* the wave-start jingle */
    render_apply_wave_colors();     /* arcade-style colors per 2 waves */
    ui_show_wave_intro();
    render_begin_playfield();
}

static void game_start(void)
{
    /* Seed the spawn RNG from the 100 Hz clock at the moment the game
     * starts: the boot-to-keypress (and, on replay, the game-over-press)
     * timing differs every run, so spawns vary from game to game.
     * Without this, cc65's rand() replays the same fixed sequence every
     * session.  game_start() runs for the first game and every replay. */
    srand((unsigned)neoGetTimer32());

    /* .bsc lines 763-772. */
    g_score = 0;
    g_wave = 1;
    g_nextBonusAt = 10000;
    g_spareCities = 0;
    g_gameOver = 0;
    g_fireWas = 0;
    g_cityStartNewGame = 1;
    g_lowWarned = 0;
    sounds_reset();
    entities_flyers_reset();        /* hide the jet/saucer sprites */
    game_start_wave();
}

/* .bsc End.Wave (lines 2137-2151): ammo + saved-cities bonus scaled by
 * the multiplier, awarded, shown, then the next wave starts. */
static void game_end_wave(void)
{
    uint8_t i;
    uint8_t alive = 0;
    uint8_t deployed;
    uint32_t bonus;

    for (i = 0; i < CITY_COUNT; ++i) {
        if (g_cityAlive[i]) {
            alive += 1;
        }
    }
    bonus = (uint32_t)(g_ammoBase + g_ammoReserve) * 5u +
            (uint32_t)alive * 100u;
    bonus *= g_multiplier;
    g_score += (int32_t)bonus;
    g_statusDirty = 1;
    entities_award_bonus_cities();
    ui_show_wave_bonus((uint16_t)bonus, alive);

    /* Arcade RebuildCities ($5ded/$5df4): earned bonus cities deploy
     * between waves, filling randomly chosen destroyed slots.  The
     * .bsc replaced destroyed cities instantly at destruction;
     * removed for parity - a killed city stays dead for the wave. */
    deployed = 0;
    while (g_spareCities > 0) {
        uint8_t dead[CITY_COUNT];
        uint8_t ndead = 0;
        uint8_t pick;

        for (i = 0; i < CITY_COUNT; ++i) {
            if (g_cityAlive[i] == 0) {
                dead[ndead] = i;
                ndead += 1;
            }
        }
        if (ndead == 0) {
            break;
        }
        pick = dead[(uint8_t)(rand() % ndead)];
        g_cityAlive[pick] = 1;
        g_spareCities -= 1;
        g_statusDirty = 1;
        deployed += 1;
    }

    /* The free-city fanfare as the deployed cities appear at the start
     * of the level (the wave-start jingle queues right behind it). */
    if (deployed > 0) {
        sfx_free_city();
    }

    /* Arcade F_WaveDoneUpdate ($5d1b): the game ends only when the
     * total city count (live + bonus) is zero at wave end.  The wave
     * is always played to completion, even with every city destroyed. */
    alive = 0;
    for (i = 0; i < CITY_COUNT; ++i) {
        if (g_cityAlive[i]) {
            alive += 1;
        }
    }
    if (alive == 0) {
        g_gameOver = 1;
        return;
    }

    g_wave = (uint8_t)(g_wave + 1);
    game_start_wave();
}

/* .bsc lines 155-161: read the saved high score (text number). */
static void highscore_load(void)
{
    FILE *f = fopen("HIGS", "r");
    char line[16];

    if (f == NULL) {
        return;
    }
    if (fgets(line, sizeof(line), f) != NULL) {
        /* atoi is 16-bit in cc65; a score past 32767 wrapped negative
         * (observed with a real 38450 save).  atol is 32-bit. */
        g_highscore = atol(line);
    }
    fclose(f);
}

/* .bsc lines 334-339: save the high score when beaten. */
static void highscore_save(void)
{
    FILE *f;

    if (g_score <= g_highscore) {
        return;
    }
    g_highscore = g_score;
    f = fopen("HIGS", "w");
    if (f != NULL) {
        fprintf(f, "%ld\n", (long)g_highscore);
        fclose(f);
    }
}

static void game_check_wave_end(void)
{
    uint16_t total = (uint16_t)(g_waveToSpawn + g_smartToSpawn);
    uint8_t f;
    uint8_t flyerPending = 0;

    /* A jet or saucer blocks the wave end while it is alive or still
     * pending (its spawn delay has not elapsed) - the wave must not
     * finish under an active flyer, and a scheduled flyer must get
     * its pass even if the missiles resolve first. */
    for (f = 0; f < FLYER_COUNT; ++f) {
        if (g_flyers[f].alive || g_flyers[f].delay > 0) {
            flyerPending = 1;
        }
    }

    /* .bsc Check.Wave.End (lines 2129-2135), extended by the Phase 11
     * flyers: a MIRV dropped by the jet or saucer must resolve (kill
     * or impact, splits included via g_waveSplitSpawned) before the
     * wave can end. */
    if (flyerPending == 0 && g_waveSpawned >= total) {
        if (g_waveResolved >= (uint16_t)(total + g_waveSplitSpawned +
                                         g_wavePlaneSpawned)) {
            game_end_wave();
        }
    }
}

#ifdef MC_DEBUG
static void print_scene_probes(void)
{
    int16_t spx;
    int16_t spy;

    /* Pixel probes read immediately after the pristine playfield is drawn;
     * expected values computed from the .bsc draw statements.  Cursor is
     * moved to clear sky rows so the text does not wrap through the
     * status line. */
    neoSetCursor(0, 3);
    printf("P GROUND=%u GTOP=%u RIDGE=%u",
           (unsigned)neoReadPixel(160, 220),   /* ground fill ink 4   */
           (unsigned)neoReadPixel(5, 206),     /* ground line ink 11  */
           (unsigned)neoReadPixel(15, 199));   /* ridge line ink 9 (the
            EFLA rasterizer steps y at x=11 due to FP rounding of -0.1,
            so x=10 sits on y=200; x=15 is mid-block at y=199) */
    neoSetCursor(0, 4);
    printf("P CITY=%u CWIN=%u CROOF=%u CANT=%u",
           (unsigned)neoReadPixel(35, 210),    /* city body ink 4     */
           (unsigned)neoReadPixel(31, 200),    /* city window ink 3   */
           (unsigned)neoReadPixel(33, 196),    /* city roof ink 11    */
           (unsigned)neoReadPixel(35, 194));   /* antenna plot ink 6  */
    neoSetCursor(0, 5);
    printf("P BSCOOP=%u BROOF=%u BFRONT=%u DOT=%u DOTBG=%u",
           (unsigned)neoReadPixel(160, 195),   /* base dome ink 3     */
           (unsigned)neoReadPixel(160, 199),   /* base roof ink 7     */
           (unsigned)neoReadPixel(160, 202),   /* base front ink 4    */
           (unsigned)neoReadPixel(146, 214),   /* ammo dot ink 3      */
           (unsigned)neoReadPixel(176, 214));  /* dot strip ink 4     */
    neoSpritePos(0, &spx, &spy);
    neoSetCursor(0, 6);
    printf("P AIM=%d,%d BLIT=%u E=%u\n", (int)spx, (int)spy,
           (unsigned)g_blitValid, (unsigned)g_blitErr);
}
#endif

int main(void)
{
    uint8_t width;
    uint8_t height;
    uint8_t major;
    uint8_t minor;
    uint8_t patch;

    /* .bsc line 17: ink 7,0. */
    neoSetTextColour(7, 0);

    printf("Missile Command C port\n");
    printf("phase 5: simulation core\n");
    printf("\n");
    neoGetVersion(&major, &minor, &patch);
    printf("Firmware API: %u.%u.%u\n", (unsigned)major, (unsigned)minor,
           (unsigned)patch);
    neoGetScreenSize(&width, &height);
    printf("Console: %ux%u\n", (unsigned)width, (unsigned)height);

    /* Distribution layout: chdir into msl-cmd/ when the bank lives
     * there, before anything file-related (high score, bank, blit
     * marker). */
    storage_probe();

    /* .bsc lines 155-161: load the saved high score before the title. */
    highscore_load();

    render_load_bank();             /* .bsc line 18: gload "graphics.gfx". */
    /* .bsc line 20: mouse.present = havemouse(). */
    g_mousePresent = neoMousePresent();
    /* .bsc line 30: last.move = time() (Move.Aim pacing). */
    g_lastMove = neoGetTimer32();
    /* Blitter scenery cache is on by default (playtested).  Create a
     * BLIT.DISABLE file in storage to force the BASIC redraw fallback. */
    g_blitEnabled = (file_exists("BLIT.DISABLE") == 0);
    /* .bsc lines 76-85: verify the bank leaves room for the cache. */
    scenery_blit_header_check();

    render_init_sprites();          /* .bsc line 197 (aim still 0,0)  */
    ui_show_title();                /* .bsc Show.Title                */
    if (g_quit) {
        /* .bsc lines 200-202: ESC on the title ends the program. */
        return 0;
    }

    /*
     * Game sessions.  On the game-over screen Y replays a fresh game
     * and N (or ESC) ends the program; fire and clicks are ignored
     * there (ui.c).
     */
    for (;;) {
        game_start();               /* .bsc Start.Game -> Start.Wave  */

#ifdef MC_DEBUG
        print_scene_probes();
#endif

        /* ------------------------------------------------------------------
         * Main loop, ported from .bsc lines 210-321 (Phase 2).
         * ------------------------------------------------------------------ */
        for (;;) {
            uint32_t now;
            uint32_t steps;
#ifdef MC_PROFILE
            uint32_t frameT;
            uint32_t t0;
#endif

            if (g_quit) {
                break;
            }
            if (g_gameOver) {
                break;
            }

            /*
             * Poll continuously until the next 4 cs simulation tick is due.
             * Firing and ESC never wait for the renderer or a long entity
             * scan (.bsc lines 216-220).
             */
            for (;;) {
                input_poll_fire();
                if (g_quit) {
                    break;
                }
                now = neoGetTimer32();
                if (now - g_sim.last >= SIM_TICK_CS) {
                    break;
                }
            }
            if (g_quit) {
                break;
            }

            /*
             * Batch elapsed ticks into one update.  A slow frame makes larger
             * steps, not slower missile travel (.bsc lines 222-230).
             */
            now = neoGetTimer32();
            steps = (now - g_sim.last) / SIM_TICK_CS;
            if (steps < 1) {
                steps = 1;
            }
            if (steps > SIM_MAX_STEPS) {
                steps = SIM_MAX_STEPS;
            }
            g_sim.last += steps * SIM_TICK_CS;
            /* .bsc line 229: sim.last is never ahead of now, so the unsigned
             * difference is well defined. */
            if (now - g_sim.last > SIM_RESYNC_CS) {
                g_sim.last = now;
            }
            g_sim.clock += steps;
            g_sim.steps = (uint8_t)steps;

            /* Rotate the start slot each frame (.bsc lines 235-239). */
            g_sim.parity ^= 1;
            g_sim.turn = (uint8_t)((g_sim.turn + 1) & 3);
            g_sim.turn5 = (uint8_t)((g_sim.turn5 + 1) % 5);

#ifdef MC_PROFILE
            frameT = now;               /* .bsc line 254 */
#endif

            input_poll_fire();          /* .bsc line 257 */
            if (g_quit) {
                break;
            }
            input_read_movement();      /* .bsc line 259 */

            /*
             * Restore cleared scenery immediately, but repaint live objects
             * once after all updates and before a possible wave transition
             * (.bsc lines 261-296).
             */
            g_redrawDefer = true;
            g_sim.end = neoGetTimer32() + 2;
#ifdef MC_PROFILE
            t0 = neoGetTimer32();
#endif
            entities_update_explosions();
#ifdef MC_PROFILE
            PROF_SPAN(expCs, t0);
            g_prof.expCount += 1;
#endif
            if (g_mousePresent) {
                input_read_mouse();     /* .bsc line 271 */
            }
            g_sim.end = neoGetTimer32() + 3;
#ifdef MC_PROFILE
            t0 = neoGetTimer32();
#endif
            entities_update_abms();
#ifdef MC_PROFILE
            PROF_SPAN(abmCs, t0);
            g_prof.abmCount += 1;
#endif
            if (g_mousePresent) {
                input_read_mouse();     /* .bsc line 279 */
            }
            g_sim.end = neoGetTimer32() + 3;
#ifdef MC_PROFILE
            t0 = neoGetTimer32();
#endif
            entities_update_enemies();
#ifdef MC_PROFILE
            PROF_SPAN(enemyCs, t0);
            g_prof.enemyCount += 1;
#endif
            entities_update_flyers();   /* jet/saucer drift, drops, despawn */
            if (g_mousePresent) {
                input_read_mouse();     /* .bsc line 287 */
            }
            g_redrawDefer = false;
            if (g_redrawPending) {
                g_redrawPending = false;
                render_redraw_dynamic();
            }
            if (g_expRoundEnabled) {
                /* .bsc lines 293-296: opt-in round-robin set advance; this is
                 * exp.round.set, distinct from the five-parity sim.turn5. */
                g_expRoundSet = (uint8_t)((g_expRoundSet + 1) % 5);
            }
            game_check_wave_end();      /* .bsc line 297 */

#ifdef MC_PROFILE
            t0 = neoGetTimer32();
#endif
            render_frame();             /* .bsc line 300: Draw.Frame */
#ifdef MC_PROFILE
            PROF_SPAN(drawCs, t0);
            g_prof.drawCount += 1;
#endif

#ifdef MC_DEBUG
            /* Aim/fire readout at a fixed cell; the smoke run asserts the
             * final value in the after-input decode. */
            {
                static uint32_t dbgNext;
                if (neoGetTimer32() >= dbgNext) {
                    int16_t spx;
                    int16_t spy;
                    dbgNext = neoGetTimer32() + 30;
                    neoSpritePos(0, &spx, &spy);
                    neoSetCursor(0, 28);
                    printf("AIM=%d,%d S=%d,%d E=%u F=%u    ",
                           (int)g_aim.x, (int)g_aim.y, (int)spx, (int)spy,
                           (unsigned)NEO_ERR, (unsigned)g_dbgFires);
                }
            }
#endif

            input_poll_fire();          /* .bsc line 305 */

#ifdef MC_PROFILE
            g_prof.frameCs += neoGetTimer32() - frameT;
            g_prof.frameCount += 1;
            if (neoGetTimer32() >= g_prof.nextFlush) {
                profile_flush();        /* .bsc lines 316-319 */
                g_prof.nextFlush = neoGetTimer32() + 500;
            }
#endif
        }

#ifdef MC_PROFILE
        profile_flush();            /* .bsc lines 323-325 */
#endif

        highscore_save();           /* .bsc lines 334-339 */
        sfx_game_over();
        if (ui_show_game_over() == 0) {
            /* N/ESC on the game-over screen: end the program.  Restore
             * the default console/graphics state before returning to
             * NeoBASIC - the wave colour scheme, sprites and sound
             * queues must not leak into the BASIC environment. */
            neoSpritesReset();
            sounds_reset();
            neoSetTextColour(7, 0);
            neoCls();
            neoGfxDefaults(0, 7, 0, 1, 0);
            break;
        }
        /* Y: replay - loop back to game_start(). */
    }
    return 0;
}
