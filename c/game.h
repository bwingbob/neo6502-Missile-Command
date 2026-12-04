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
 * Phase 9 comparison against the BASIC baselines in optimize-plan.md. */
/* #define MC_PROFILE 1 */

#endif /* GAME_H */
