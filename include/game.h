/*
 * game.h - shared constants and configuration for the Missile Command C port.
 *
 * The C build is the project's source of truth.  Values originated in
 * missile_command.bsc (the retired NeoBasic original; recoverable from
 * git history) and, where later changed, from the arcade ROM; see
 * port-to-c-plan.md.  When a constant is retuned, it is changed here
 * first.
 */

#ifndef GAME_H
#define GAME_H

#include <stdint.h>

#include "neo6502_api.h"

/* ------------------------------------------------------------------ */
/* World geometry (missile_command.bsc lines 28, 190-195)               */
/* ------------------------------------------------------------------ */

#define SCREEN_W        320
#define SCREEN_H        240
#define GROUND_Y        206
#define CITY_COUNT      6
#define CITY_X          { 35, 75, 115, 205, 245, 285 }

/* ------------------------------------------------------------------ */
/* Simulation clock (.bsc lines 29, 219-230)                            */
/* ------------------------------------------------------------------ */

#define SIM_TICK_CS     4       /* centiseconds per simulation tick     */
#define SIM_MAX_STEPS   4       /* max ticks batched per frame          */
#define SIM_RESYNC_CS   40      /* resync sim.last if further behind    */

/* ------------------------------------------------------------------ */
/* Input (.bsc lines 29-36; USB HID usage codes)                        */
/* ------------------------------------------------------------------ */

#define MC_KEY_LEFT     0x50    /* 80 in .bsc  */
#define MC_KEY_RIGHT    0x4F    /* 79 in .bsc  */
#define MC_KEY_UP       0x52    /* 82 in .bsc  */
#define MC_KEY_DOWN     0x51    /* 81 in .bsc  */
#define MC_KEY_FIRE     0x1D    /* 29 in .bsc: Z */
#define AIM_SPEED       2
#define AIM_MIN_X       8
#define AIM_MAX_X       312
#define AIM_MIN_Y       8
#define AIM_MAX_Y       185

/* ------------------------------------------------------------------ */
/* Ammo and entities (.bsc lines 143-144, 165-188)                      */
/*                                                                      */
/* Arcade cross-check (rev 3 disassembly, 6502disassembly.com):         */
/*   - 8 in-flight ABM slots (LaunchAbm $52bd scans 8)                  */
/*   - 8 ICBM/smart-bomb slots, shared (UpdateIcbms $5337 walks 8;      */
/*     "we can have up to 8 bombs/ICBMs" $5685)                         */
/*   - 3 silos x up to 10 ABMs each = 30 per wave (abms_left $a0)       */
/*   - 20 explosion slots (CreateExplosion wraps next_expl_slot at      */
/*     19, $587c; UpdateExplosions runs 5 sets of 4, $5461)             */
/* ------------------------------------------------------------------ */

/* Launcher ammo (Atari 8-bit model): 30 ABMs per wave, 6 loaded in the
 * launch pad at a time; when the loaded 6 are gone the next 6 load
 * (sources: 5200 manual, retrogames.biz, GameFAQs A800 FAQ). */
#define AMMO_BASE       6
#define AMMO_RESERVE    24
#define MAX_ENEMIES     8       /* arcade: 8 ICBM/bomb slots, shared    */
#define ABM_SLOTS       8       /* arcade: 8 in-flight ABM slots        */
#define EXP_SLOTS       20      /* arcade value; the .bsc used 10 (a
                                 * BASIC CPU compromise).  Allocation
                                 * still reuses the oldest slot (the
                                 * .bsc order scan - equivalent to the
                                 * arcade's round-robin overwrite).    */
#define TRAIL_VERTS     32      /* bounded smart-trail ring (.bsc line 172) */

/* ABM flight.  The arcade's UpdateAbms ($53dd-$53e8) moves each ABM 3
 * path-units per frame from the OUTER launchers and 7 from the MIDDLE
 * one; our single central base maps to the middle launcher.  Scaled to
 * our playfield (see the ICBM note below): 7 units/frame * 60 Hz * 1.06
 * = 445 px/s = 17.8 px per 4 cs tick (the .bsc's fixed 12 px/tick is
 * superseded). */
#define ABM_VSCALE      4557

/* Incoming speed per wave (8.8 px per 4 cs tick), ported from the
 * arcade's icbm_spd tables ($60a3/$60b2, rev 3).  The arcade moves each
 * missile 1 px every (delay + 1) frames at 60 Hz, the per-wave delay D
 * giving 60/(D+1) native px/s (the native fall is ~200 px: spawn y222
 * down to the city line at ~22).  Our fall is 212 px, so speeds are
 * scaled x1.06 to match the arcade's fall times: px/s = 63.6/(D+1), and
 * the 8.8 px/tick value = px/s * 10.24 (25 ticks/s).  Wave 15+ and the
 * arcade's full-speed mode ($5a2e zeroes the delay) share the last
 * entry.  The .bsc's (90+12w)*64/25 cap-819 formula is superseded. */
#define ICBM_SPD_FULL   651

/* X-zone buckets exist in .bsc as a CPU optimisation; the C port scans the
 * 8 slots linearly and does not use them (port-to-c-plan.md, deviation 1). */
/* #define ZONE_WIDTH 40 */

/* ------------------------------------------------------------------ */
/* Build flags                                                          */
/* ------------------------------------------------------------------ */

/* Define MC_PROFILE to build the frame-time instrumentation used by the
 * Phase 9 comparison against the BASIC baselines in optimize-plan.md.
 * Pass extra compiler flags via env MC_EXTRA_FLAGS (e.g. "-DMC_PROFILE",
 * "-DMC_DEBUG"); the VS Code tasks use it.  Timing granularity is the
 * 100 Hz firmware timer (1 cs), matching the .bsc profiler. */
/* #define MC_PROFILE 1 */

/* ------------------------------------------------------------------ */
/* Shared game state (defined in main.c; mirrors .bsc globals)          */
/* ------------------------------------------------------------------ */

typedef struct {
    uint32_t last;      /* .bsc sim.last: time the next tick is due   */
    uint32_t clock;     /* .bsc sim.clock: simulation tick counter    */
    uint8_t  parity;    /* .bsc sim.parity: toggles each frame        */
    uint8_t  turn;      /* .bsc sim.turn: 0..3 enemy rotation         */
    uint8_t  turn5;     /* .bsc sim.turn5: 0..4 five-parity rotation  */
    uint8_t  steps;     /* .bsc sim.steps: ticks batched this frame   */
    uint32_t end;       /* .bsc sim.end: update-pass deadline (cs)    */
} Sim;

extern Sim      g_sim;
extern uint8_t  g_quit;            /* .bsc quit.game                     */
extern uint8_t  g_gameOver;        /* .bsc game.over                     */
extern uint8_t  g_mousePresent;    /* .bsc mouse.present                 */
extern uint8_t  g_redrawDefer;     /* .bsc redraw.defer                  */
extern uint8_t  g_redrawPending;   /* .bsc redraw.pending                */
extern uint8_t  g_expRoundEnabled; /* .bsc exp.round.enabled (opt-in)    */
extern uint8_t  g_expRoundSet;     /* .bsc exp.round.set (opt-in)        */

/* ------------------------------------------------------------------ */
/* Game flow state (Phase 3; .bsc globals, defined in game.c)           */
/* ------------------------------------------------------------------ */

typedef struct {
    int16_t  x, y;              /* crosshair, clamped 8..312 / 8..185    */
    int16_t  rx, ry;            /* 8.8 fractional motion (Phase 4)       */
    int16_t  drawnX, drawnY;    /* .bsc aim.drawn.x/y                    */
    uint8_t  drawnImg;          /* .bsc aim.drawn.img ($80/$81 blink)    */
} Aim;

extern Aim       g_aim;
extern int32_t   g_score;          /* .bsc score                            */
extern int32_t   g_highscore;      /* .bsc highscore (storage/HIGS)         */
extern uint8_t   g_wave;
extern uint8_t   g_multiplier;
extern uint8_t   g_spareCities;
extern uint32_t  g_nextBonusAt;
extern uint8_t   g_ammoBase;
extern uint8_t   g_ammoReserve;
extern int16_t   g_ammoDrawn;      /* -1 = nothing drawn yet                */
extern uint8_t   g_statusDirty;
extern uint8_t   g_baseDamaged;
extern uint16_t  g_baseHitTimer;
extern uint8_t   g_cityAlive[CITY_COUNT];
extern const int16_t g_cityX[CITY_COUNT];
extern uint8_t   g_blitEnabled;    /* .bsc blit.enabled (BLIT.ENABLE probe) */
extern uint8_t   g_blitValid;      /* .bsc blit.valid                       */
extern uint8_t   g_blitErr;        /* last blitter DERROR (debug builds)    */
extern uint8_t   g_fireWas;
extern uint8_t   g_cityStartNewGame;
extern uint8_t   g_citiesDestroyedWave;  /* destroyed this wave (arcade
                                          * cities_destroyed; feeds the
                                          * 3-city target cap)          */
extern uint8_t   g_fullSpeed;           /* arcade full_speed_flag: no
                                         * ABMs/explosions/ammo left ->
                                         * everything moves at 1 px per
                                         * frame until the wave ends   */
extern uint16_t  g_waveToSpawn;
extern uint16_t  g_smartToSpawn;
extern uint8_t   g_colorBg;
extern uint8_t   g_colorBand;
extern uint8_t   g_colorCity;
extern uint8_t   g_colorTrail;
extern uint8_t   g_colorAbm;
extern uint16_t  g_icbmSpawned;
extern uint16_t  g_smartSpawned;
extern uint16_t  g_waveSpawned;
extern uint16_t  g_waveResolved;
extern uint16_t  g_waveSplitSpawned;
extern uint8_t   g_waveMirvSplit;
extern uint8_t   g_enemyN;         /* .bsc enemy.n                          */
extern uint8_t   g_abmActive;
extern uint8_t   g_expActive;

/* ABM/explosion machinery (Phase 5a). */
extern uint8_t   g_abmOverloadEnabled;  /* .bsc abm.overload.enabled       */
extern uint8_t   g_abmOverloadLimit;    /* .bsc abm.overload.limit         */
extern uint8_t   g_fireGateOff;         /* harness bypass for the arcade
                                         * fire-budget gate (parity and
                                         * fixed-load benches)             */
extern int16_t   g_expNew;              /* .bsc exp.new (-1 = none)        */
extern uint32_t  g_expSerial;           /* .bsc exp.serial                 */
extern uint8_t   g_expCursor;           /* blast round-robin cursor        */
extern uint16_t  g_overloadCount;       /* .bsc profile.overload.count     */
extern uint8_t   g_lowWarned;           /* last-batch warning fired        */

/* Flying jet and saucer (Phase 11 enhancement, beyond .bsc parity; the
 * .bsc game has none).  Each crosses the sky once per wave at a fixed
 * altitude in a random direction and drops one MIRV at a random point
 * if not shot down first. */
#define FLYER_JET       0
#define FLYER_SAUCER    1
#define FLYER_COUNT     2
#define FLYER_SPEED     384    /* 8.8 px per update cycle = 1.5 px
                                * (25% slower than the first 2 px/cycle
                                * after playtest feedback)             */
#define IMG_JET         0x8E   /* 16x16 sprite, drawn facing right       */
#define IMG_SAUCER      0x8F
#define IMG_SMART       0x90   /* smart missile head: arcade half-diamond */

/* Blast discs: rendered as bitmap fills (render.c's render_blast_fill)
 * with the arcade's 3/8 octagon geometry - this firmware build composites
 * 32x32 bank sprites at the wrong size and its sprite-position readback
 * does not track them (verified), so the sprite layer is not used for
 * blasts. */

typedef struct {
    uint8_t  alive;
    uint8_t  dir;          /* 0 = left-to-right, 1 = right-to-left   */
    uint8_t  dropped;      /* its MIRV is away                       */
    int16_t  x;
    int16_t  y;
    int16_t  dropX;        /* MIRV drops when this x is crossed      */
    int16_t  rem;          /* 8.8 movement remainder (0..255)        */
    uint16_t delay;        /* cycles until spawn (0 = unscheduled)   */
} Flyer;

extern Flyer     g_flyers[FLYER_COUNT];
extern uint16_t  g_wavePlaneSpawned;    /* dropped MIRVs pending resolution */


/* MC_DEBUG event stream (frame,kind,slot notes; harness/oracle parity). */
extern char       g_dbgEvents[100];

/* Input state (Phase 4). */
extern int16_t   g_mouseLastX;     /* .bsc mouse.last.x (-1 sentinel)       */
extern int16_t   g_mouseLastY;     /* .bsc mouse.last.y                     */
extern uint8_t   g_mousePress;     /* .bsc mouse.press (this poll)          */
extern uint32_t  g_lastMove;       /* .bsc last.move (cs, Move.Aim pacing)  */
extern uint16_t  g_dbgFires;       /* MC_DEBUG: fire_abm() call counter     */

#endif /* GAME_H */
