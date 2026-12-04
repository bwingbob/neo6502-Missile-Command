/*
 * game.h - shared constants and configuration for the Missile Command C port.
 *
 * Values are ported verbatim from missile_command.bsc (the behavioural
 * source of truth); see port-to-c-plan.md.  Nothing here changes gameplay:
 * when a constant is retuned, it is changed in .bsc first, then here.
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
/* ------------------------------------------------------------------ */

#define AMMO_BASE       10
#define AMMO_RESERVE    20
#define MAX_ENEMIES     8
#define ABM_SLOTS       8
#define EXP_SLOTS       10
#define TRAIL_VERTS     32      /* bounded smart-trail ring (.bsc line 172) */

/* X-zone buckets exist in .bsc as a CPU optimisation; the C port scans the
 * 8 slots linearly and does not use them (port-to-c-plan.md, deviation 1). */
/* #define ZONE_WIDTH 40 */

/* ------------------------------------------------------------------ */
/* Build flags                                                          */
/* ------------------------------------------------------------------ */

/* Define MC_PROFILE to build the frame-time instrumentation used by the
 * Phase 9 comparison against the BASIC baselines in optimize-plan.md.
 * build.sh / build.ps1 add -DMC_PROFILE when env MC_PROFILE=1.  Timing
 * granularity is the 100 Hz firmware timer (1 cs), matching the .bsc
 * profiler; finer resolution may be needed for the C frame budget. */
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

#endif /* GAME_H */
