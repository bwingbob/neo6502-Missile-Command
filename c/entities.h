/*
 * entities.h - enemy, ABM, and explosion state (ported from missile_command.bsc).
 *
 * Phase 5 (port-to-c-plan.md).  Structs mirror the .bsc arrays exactly:
 * 8 enemy slots with a 32-vertex bounded trail ring, 8 ABM slots with 8.8
 * fixed-point velocity and remainder, 10 explosion slots with slot reuse.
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
    uint8_t  kind;              /* normal / smart / mirv                 */
    uint8_t  alive;
    uint8_t  target;
    uint8_t  dodgeDir;          /* one stored escape direction           */
    int16_t  lastTick;          /* per-slot catch-up (.bsc enemy.last)   */
    int16_t  drawnX, drawnY;    /* incremental head draw state           */
    int16_t  drawnImg;          /* .bsc enemy.drawnimg ($84+kind, -999)  */
    uint8_t  vtxN;              /* trail ring count (0..TRAIL_VERTS)     */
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
    int16_t  drawn;             /* .bsc exp.drawn (frame drawn, -1 none) */
    uint16_t hit2, dodge2;      /* squared thresholds                    */
    int16_t  lastTick;
    uint8_t  hadTarget;         /* ended an ABM flight: erase its trail  */
    int16_t  tx, ty;
} Explosion;

extern Enemy      g_enemies[MAX_ENEMIES];
extern Abm        g_abms[ABM_SLOTS];
extern Explosion  g_explosions[EXP_SLOTS];

/* Update passes (Phase 5 fills these; .bsc Update.Explosions/ABMs/Enemies). */
void entities_update_explosions(void);
void entities_update_abms(void);
void entities_update_enemies(void);

/* .bsc Fire.ABM (lines 968-1024): overload guard, slot search, launch-time
 * 8.8 velocity, ammo decrement.  Phase 5 fills the body. */
void entities_fire_abm(void);

#endif /* ENTITIES_H */
