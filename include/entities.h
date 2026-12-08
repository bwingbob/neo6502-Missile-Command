/*
 * entities.h - enemy, ABM, and explosion state (ported from missile_command.bsc).
 *
 * Phase 5 (port-to-c-plan.md).  Structs mirror the .bsc arrays exactly:
 * 8 enemy slots with a 32-vertex bounded trail ring, 8 ABM slots with 8.8
 * fixed-point velocity and remainder, 20 explosion slots with slot reuse
 * (the .bsc used 10; the arcade's 20 is carried since Phase 12).
 */

#ifndef ENTITIES_H
#define ENTITIES_H

#include <stdint.h>

#include "game.h"

typedef struct {
    int16_t  x, y;              /* integer position                      */
    int16_t  rx, ry;            /* 8.8 position remainders (.bsc .rx/.ry) */
    int16_t  vx, vy;            /* 8.8 velocity per tick                 */
    int16_t  sx, sy;            /* spawn point (straight-trail fallback) */
    int16_t  tx;                /* target x (full-speed re-aim)          */
    uint8_t  kind;              /* normal (0) / smart bomb (2)           */
    uint8_t  alive;
    uint8_t  target;
    uint8_t  dodgeDir;          /* one stored escape direction           */
    int16_t  lastTick;          /* per-slot catch-up (.bsc enemy.last)   */
    int16_t  drawnX, drawnY;    /* incremental head draw state           */
    int16_t  drawnImg;          /* .bsc enemy.drawnimg ($84+kind, -999)  */
    uint8_t  vtxN;              /* trail ring count (0..TRAIL_VERTS)     */
    int16_t  vtx[TRAIL_VERTS];  /* bend points (.bsc enemy.vtx(n,j))     */
    int16_t  vty[TRAIL_VERTS];
    uint8_t  zone;              /* unused in C (see game.h); kept for map */
} Enemy;

typedef struct {
    int16_t  x, y;
    int16_t  rx, ry;
    int16_t  vx, vy;
    int16_t  tx, ty;            /* launch-time target (.bsc abm.tx/.ty)  */
    uint8_t  alive;
    int16_t  lastTick;
    int16_t  drawnX, drawnY;
    int16_t  drawnImg;          /* .bsc abm.drawnimg ($83 live, -999)    */
} Abm;

typedef struct {
    int16_t  x, y;
    uint8_t  age;
    uint8_t  alive;
    uint8_t  radius;
    uint8_t  hit;               /* .bsc exp.hit (unsquared threshold)    */
    uint8_t  dodge;             /* .bsc exp.dodge                        */
    int16_t  drawn;             /* .bsc exp.drawn (unused: blasts render
                                 * as sprites; kept for struct parity) */
    uint16_t hit2, dodge2;      /* squared thresholds                    */
    int16_t  lastTick;
    uint8_t  hadTarget;         /* ended an ABM flight: erase its trail;
                                 * also the arcade's exploding-ABM marker
                                 * for the fire budget (enemy-side
                                 * explosions leave it clear)          */
    int16_t  tx, ty;
    uint32_t order;             /* .bsc exp.order (creation sequence)    */
} Explosion;

extern Enemy      g_enemies[MAX_ENEMIES];
extern Abm        g_abms[ABM_SLOTS];
extern Explosion  g_explosions[EXP_SLOTS];
extern const uint8_t g_expRadiiPx[29];   /* arcade radius sequence, x1.2 */
#define EXP_SEQ_END 27                  /* last walked index ($1b) */

/* Update passes (Phase 5 fills these; .bsc Update.Explosions/ABMs/Enemies). */
void entities_update_explosions(void);
void entities_update_abms(void);
void entities_update_enemies(void);

/* .bsc Fire.ABM (lines 968-1024): overload guard, arcade 16/20 fire
 * budget, slot search, launch-time 8.8 velocity, ammo decrement. */
void entities_fire_abm(void);

/* .bsc Create.Explosion (lines 1567-1608): allocate or reuse the oldest
 * slot, init state, draw.  Sets g_expNew (-1 when nothing was created). */
void entities_create_explosion(int16_t x, int16_t y);

/* .bsc Request.Redraw (lines 1820-1826). */
void entities_request_redraw(void);

/* .bsc Destroy.Enemy (lines 1368-1386): the full side effects - zone
 * removal (skipped: no zones in C), trail clearing, score, bonus cities,
 * chain explosion, wave.resolved. */
void entities_destroy_enemy(uint8_t n);

/* .bsc Award.Bonus.Cities (lines 2121-2127): spare cities on score
 * thresholds; used by Destroy.Enemy and End.Wave. */
void entities_award_bonus_cities(void);

/* Target selection, ported from the arcade's SetIcbmTarget ($5791-$580b)
 * and adapted to one base: random among untargeted ALIVE cities; the
 * base when no untargeted city is left or the wave's 3-city cap is
 * reached (destroyed this wave + currently-targeted-live cities >= 3);
 * doubles up on an already-targeted city when the base is targeted;
 * final fallback picks a random alive target. */
uint8_t entities_pick_target(void);
uint8_t entities_pick_rnd_bit(uint8_t mask);

/* Deterministic body of .bsc Spawn.Enemy (lines 1025-1094): fill slot i
 * from (kind, target, tx, x, y) with launch velocity from the wave speed
 * formula.  The rand-driven wrapper (spawn timing, target choice, spawn x)
 * is not parity-compared. */
void entities_spawn_enemy_at(uint8_t i, uint8_t kind, uint8_t target,
                             int16_t tx, int16_t x, int16_t y);

/* .bsc Clear.Explosion.Area (lines 1920-1952) is retired: blasts render
 * as sprites (no bitmap pollution), so expiry/eviction just hide the
 * slot's sprite. */

/* Flying jet and saucer (Phase 11 enhancement, not in the .bsc).  See
 * game.h for the state.  All three are driven from main.c's update
 * cycle and the wave flow. */
void entities_flyers_reset(void);           /* hide sprites, park slots */
void entities_flyers_schedule(void);        /* per-wave spawn chance    */
void entities_update_flyers(void);          /* move, drop, despawn      */

#endif /* ENTITIES_H */
