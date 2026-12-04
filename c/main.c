/*
 * main.c - Missile Command C port: skeleton + simulation clock (Phase 2).
 *
 * Build with build.sh (Linux/WSL) or build.ps1 (Windows + WSL).  Run with:
 *   neo mc.neo
 *
 * The main loop is ported literally from missile_command.bsc lines 210-321:
 * free-running input poll until the next 4 cs simulation tick is due, batch
 * 1-4 elapsed ticks, update explosions -> ABMs -> enemies with mouse
 * re-reads between passes, deferred dynamic redraw, draw, wave-end check.
 * Behavioural notes are from .bsc; when a constant is retuned it changes
 * there first.
 *
 * MC_PROFILE builds add the .bsc profiler replacement: per-pass and frame
 * timing at 100 Hz resolution, flushed to storage/PROFILE.DAT every 500 cs
 * and at exit (mirrors .bsc Flush.Profile, lines 503-554).
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdbool.h>
#include <stdio.h>

#include "game.h"
#include "entities.h"
#include "input.h"
#include "render.h"
#include "ui.h"

/* Shared game state (.bsc globals). */
Sim      g_sim;
uint8_t  g_quit;
uint8_t  g_gameOver;
uint8_t  g_mousePresent;
uint8_t  g_redrawDefer;
uint8_t  g_redrawPending;
uint8_t  g_expRoundEnabled;     /* .bsc default: off; opt-in not ported yet */
uint8_t  g_expRoundSet;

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
        fclose(f);
    }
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

/* ------------------------------------------------------------------ */
/* Game flow stubs (Phase 8 fills these; .bsc Start.Game/Check.Wave.End) */
/* ------------------------------------------------------------------ */

static void game_start(void)        { }
static void game_check_wave_end(void) { }

int main(void)
{
    uint8_t width;
    uint8_t height;
    uint8_t major;
    uint8_t minor;
    uint8_t patch;

    /* Paper colour 0x90 is masked to palette index 0 (black); console cells
     * stay black so later graphics are unobstructed (skill runtime.md). */
    neoSetTextColour(INK_LIGHT_GREY, PAPER_BLACK_TRANSP);
    neoCls();

    printf("Missile Command C port\n");
    printf("phase 2: sim clock skeleton\n");
    printf("\n");

    neoGetVersion(&major, &minor, &patch);
    printf("Firmware API: %u.%u.%u\n", (unsigned)major, (unsigned)minor,
           (unsigned)patch);
    neoGetScreenSize(&width, &height);
    printf("Console: %ux%u\n", (unsigned)width, (unsigned)height);

    /* .bsc line 20: mouse.present = havemouse(). */
    g_mousePresent = neoMousePresent();

    ui_show_title();                /* stub; .bsc Show.Title */
    game_start();                   /* stub; .bsc Start.Game */

    /* .bsc line 40: sim.last = time(). */
    g_sim.last = neoGetTimer32();

#ifdef MC_PROFILE
    g_prof.nextFlush = g_sim.last + 500;    /* .bsc line 91 */
#endif

    /* ------------------------------------------------------------------
     * Main loop, ported from .bsc lines 210-321.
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
        /* .bsc line 229: if sim.last < sim.now-40 then sim.last = sim.now.
         * sim.last is never ahead of now (steps = min(4, diff/4)), so the
         * unsigned difference is well defined. */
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
    profile_flush();                /* .bsc lines 323-325 */
#endif

    /* Highscore save arrives in Phase 8 (.bsc lines 334-339). */
    ui_show_game_over();            /* stub; .bsc Show.Game.Over */
    return 0;
}
