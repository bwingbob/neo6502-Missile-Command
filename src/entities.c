/*
 * entities.c - enemy/ABM/explosion simulation.
 *
 * Phase 5a: Fire.ABM, Update.ABMs, Create.Explosion and their helpers,
 * ported from missile_command.bsc.  Arithmetic-semantics notes:
 *
 *   - BASIC int() is FLOOR (firmware maths function 17 is literally
 *     floor()); C division truncates toward zero, so negative quotients
 *     are corrected explicitly.
 *   - BASIC \ is C integer division (firmware group 4 function 4 is
 *     i1/i2), i.e. truncation toward zero.
 *   - BASIC sqr() is a float sqrt.  The launch velocities use d as a
 *     16.4 fixed-point value (dS = isqrt(len2 << 8) = floor(d*16)), which
 *     keeps everything in 32-bit cc65 arithmetic and reproduces the float
 *     result to <= 1 velocity LSB for any in-game target distance
 *     (d >= 11 px).  int(dx/d*3072) becomes floor(dx*3072*16/dS).
 *   - BASIC && of booleans maps to C logical &&; & of booleans to &&.
 */

#include "entities.h"
#include "render.h"
#include "scenery.h"
#include "sounds.h"
#include "input.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Enemy      g_enemies[MAX_ENEMIES];
Abm        g_abms[ABM_SLOTS];
Explosion  g_explosions[EXP_SLOTS];

/* ------------------------------------------------------------------ */
/* Integer helpers (32-bit only; cc65 has no 64-bit types)              */
/* ------------------------------------------------------------------ */

/* Floor square root of a 32-bit value (classic bit-by-bit).  1UL because
 * cc65's unsigned int is 16 bits. */
static uint32_t isqrt32(uint32_t n)
{
    uint32_t res = 0;
    uint32_t bit = 1UL << 30;

    while (bit > n) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (n >= res + bit) {
            n -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return res;
}

/* d as an 8.8 fixed point: floor(d*256) for ANY len2 that fits uint32.
 * Enemy launches reach len2 ~ 123k, whose << 16 would overflow a 32-bit
 * isqrt input, so compute in two steps: d0 = floor(sqrt(len2)); the
 * fraction is r*256/(2*d0) with r = len2 - d0^2 (the true denominator
 * sqrt(d0^2+r)+d0 lies within one unit of 2*d0, so the extra error is
 * at most about 0.6/256 of d). */
static uint32_t sqrt8_8(uint32_t len2)
{
    uint32_t d0 = isqrt32(len2);
    uint32_t r = len2 - d0 * d0;
    uint32_t dS = d0 << 8;

    if (r != 0 && d0 != 0) {
        dS += r * 256u / (2 * d0);
    }
    return dS;
}

/* floor(v * 256 / dS) with floor() semantics matching BASIC int(), where
 * dS is the float sqrt as an 8.8 fixed point.  The numerator v*256 stays
 * under 2^31, so plain long division suffices. */
static int32_t scaled_floor(int32_t v, uint32_t dS)
{
    uint32_t n;
    uint32_t q;

    if (v < 0) {
        n = (uint32_t)(-v);
    } else {
        n = (uint32_t)v;
    }
    q = (n * 256u) / dS;
    if (v < 0) {
        if ((n % dS) != 0) {
            q += 1;             /* floor(-x/d) = -ceil(x/d)             */
        }
        return -(int32_t)q;
    }
    return (int32_t)q;
}

/* ------------------------------------------------------------------ */
/* Slot parking and redraw (.bsc Park.ABM / Request.Redraw)             */
/* ------------------------------------------------------------------ */

static void park_abm(uint8_t i)
{
    g_abms[i].drawnX = -999;
    g_abms[i].drawnY = -999;
    g_abms[i].drawnImg = -1;
}

void entities_request_redraw(void)
{
    if (g_redrawDefer) {
        g_redrawPending = 1;
    } else {
        render_redraw_dynamic();
    }
}

/* ------------------------------------------------------------------ */
/* Fire.ABM (.bsc lines 968-1020)                                       */
/*                                                                      */
/* On top of the .bsc's opt-in overload guard, the port now carries the */
/* ARCADE fire budget (rev 3 CheckFireButtons, $526b-$5284): a press is */
/* refused when (in-flight + exploding ABMs) reaches 16, or when the    */
/* total active ordnance - that sum, plus live ICBMs/smart bombs,       */
/* exploding ICBMs/bombs, and one per active flier - reaches 20 (the    */
/* arcade's explosion-slot count).  This is the arcade's frame-rate     */
/* protection.  Exploding ABMs are the explosions created by ABM        */
/* detonations (hadTarget); every other explosion is enemy-side.        */
/* The arcade plays SFX_CANT_FIRE ($80) on a refused press; this        */
/* firmware rejects SFX presets >= $14, so the press gets the           */
/* tweet-tweet (sfx_fire_fail) instead.                                 */
/* Not ported: the arcade's crosshair HIDING on a refused press ($5269).
 * The refuse half of that rule is carried by the .bsc guard's no-enemy
 * check, extended with the flyers: with no missiles but the jet or
 * saucer up, firing is allowed (the arcade lets you shoot them down);
 * with a truly empty sky, the press is refused.                        */
/* Harnesses that verify .bsc parity (abmtest) or maintain a fixed load */
/* (benchtest) set g_fireGateOff.                                       */
/* ------------------------------------------------------------------ */

/* The arcade budget check.  Returns 1 when a launch is allowed. */
static uint8_t arcade_fire_budget(void)
{
    uint8_t abmExpl = 0;
    uint8_t icbmExpl = 0;
    uint8_t total;
    uint8_t i;

    for (i = 0; i < EXP_SLOTS; ++i) {
        if (g_explosions[i].alive == 0) {
            continue;
        }
        if (g_explosions[i].hadTarget) {
            abmExpl += 1;           /* exploding ABM  */
        } else {
            icbmExpl += 1;          /* exploding ICBM/bomb */
        }
    }
    total = (uint8_t)(g_abmActive + abmExpl);
    if (total >= 16) {
        return 0;                   /* ABM budget exhausted */
    }
    total = (uint8_t)(total + g_enemyN + icbmExpl);
    for (i = 0; i < FLYER_COUNT; ++i) {
        if (g_flyers[i].alive) {
            total += 1;             /* the arcade counts its one flier */
        }
    }
    return (uint8_t)(total < 20);
}

void entities_fire_abm(void)
{
    uint8_t i;
    uint8_t found = 0;
    uint8_t allowed = 1;
    int32_t dx;
    int32_t dy;
    int32_t t;
    uint32_t len2;
    uint32_t dS;

#ifdef MC_DEBUG
    g_dbgFires += 1;
#endif

    if (g_abmOverloadEnabled) {
        if (g_abmActive >= g_abmOverloadLimit) {
            allowed = 0;
            g_overloadCount += 1;
        }
        if (g_enemyN == 0) {
            /* The .bsc guard refuses when no enemy missile is in
             * flight - but the flyers are shootable targets too (the
             * arcade lets you kill the plane and saucer), so a lone
             * flier still lets a press through.  Refusing with a
             * flyer up locked the player out of shooting it at all
             * (the playtest report). */
            uint8_t f;
            uint8_t hostile = 0;

            for (f = 0; f < FLYER_COUNT; ++f) {
                if (g_flyers[f].alive) {
                    hostile = 1;
                    break;
                }
            }
            if (hostile == 0) {
                allowed = 0;
            }
        }
    }
    if (allowed && g_fireGateOff == 0) {
        if (arcade_fire_budget() == 0) {
            allowed = 0;            /* arcade 16/20 budget: refuse */
            g_overloadCount += 1;
        }
    }

    if (g_ammoBase > 0 && allowed) {
        for (i = 0; i < ABM_SLOTS; ++i) {
            if (found == 0 && g_abms[i].alive == 0) {                g_abms[i].alive = 1;
                g_abmActive += 1;
                g_abms[i].x = 160;
                g_abms[i].y = 196;
                g_abms[i].tx = g_aim.x;         /* .bsc int(aim.x)      */
                g_abms[i].ty = g_aim.y;
                g_abms[i].drawnX = g_abms[i].x;
                g_abms[i].drawnY = g_abms[i].y;
                g_abms[i].drawnImg = 0x83;
                g_abms[i].lastTick = (int16_t)g_sim.clock;

                dx = (int32_t)g_abms[i].tx - 160;
                dy = (int32_t)g_abms[i].ty - 196;
                len2 = (uint32_t)(dx * dx + dy * dy);
                /* .bsc: d = sqr(...); if d < 1 then d = 1.  Only len2 == 0
                 * can produce d < 1 for integer inputs.  dS = floor(d *
                 * 256) as an 8.8 fixed point. */
                dS = (len2 == 0) ? 256u : sqrt8_8(len2);
                t = dx * ABM_VSCALE;
                g_abms[i].vx = (int16_t)scaled_floor(t, dS);
                t = dy * ABM_VSCALE;
                g_abms[i].vy = (int16_t)scaled_floor(t, dS);
                g_abms[i].rx = 0;
                g_abms[i].ry = 0;

                g_ammoBase -= 1;
                g_statusDirty = 1;
                if (g_ammoBase == 0) {
                    /* Atari 8-bit: the next 6 load as the pad empties. */
                    uint8_t load = (g_ammoReserve >= AMMO_BASE)
                                       ? AMMO_BASE : g_ammoReserve;

                    g_ammoBase = load;
                    g_ammoReserve = (uint8_t)(g_ammoReserve - load);
                }
                if (g_lowWarned == 0 &&
                    (uint8_t)(g_ammoBase + g_ammoReserve) <= AMMO_BASE) {
                    /* The last batch: low-ammo warning (once). */
                    g_lowWarned = 1;
                    sfx_low_ammo();
                }
                found = 1;
                sfx_abm_launch();   /* the launch whoosh */
            }
        }
        if (found == 0) {
            sfx_fire_fail();        /* every ABM slot busy: tweet tweet */
        }
    } else {
        sfx_fire_fail();            /* out of ammo (or overload-guarded) */
    }
}

/* ------------------------------------------------------------------ */
/* ABM trail helpers (.bsc Draw.Trail.Segment / Clear.ABM.Trail)         */
/* ------------------------------------------------------------------ */

/* .bsc Clear.ABM.Trail (lines 628-656): clear the flight's bounding box,
 * restore the scenery band, request a dynamic repaint. */
static void clear_abm_trail(uint8_t i)
{
    int16_t x1 = 160;
    int16_t y1 = 196;
    int16_t x2 = g_abms[i].x;
    int16_t y2 = g_abms[i].y;
    int16_t t;

    if (x2 < x1) {
        t = x1; x1 = x2; x2 = t;
    }
    if (y2 < y1) {
        t = y1; y1 = y2; y2 = t;
    }
    x1 = (int16_t)(x1 - 1);
    if (x1 < 0) {
        x1 = 0;
    }
    x2 = (int16_t)(x2 + 1);
    if (x2 > 319) {
        x2 = 319;
    }
    y1 = (int16_t)(y1 - 1);
    if (y1 < 20) {
        y1 = 20;
    }
    y2 = (int16_t)(y2 + 1);
    if (y2 > 239) {
        y2 = 239;
    }
    neoGfxColour(g_colorBg);
    neoGfxSolid(1);
    neoDrawRect(x1, y1, x2, y2);
    scenery_restore_band(x1, y1, x2, y2);
    entities_request_redraw();
}

/* ------------------------------------------------------------------ */
/* Update.ABMs (.bsc lines 1440-1565)                                   */
/* ------------------------------------------------------------------ */

void entities_update_abms(void)
{
    uint8_t k;

    if (g_abmActive == 0) {
        return;                 /* .bsc wraps the pass in abm.active > 0 */
    }
    for (k = 0; k < 4; ++k) {
        uint8_t n;
        uint8_t i;
        int32_t steps;
        int32_t ox;
        int32_t oy;
        int32_t nx;
        int32_t ny;
        int32_t ymin;
        int32_t ymax;
        uint8_t hit;
        int32_t vx;
        int32_t vy;
        int32_t len2;
        int32_t wx;
        int32_t wy;
        int32_t dx;
        int32_t dy;
        int32_t dot;
        int32_t t4;
        int32_t cx;
        int32_t cy;
        int16_t ix;
        int16_t iy;

        if (neoGetTimer32() >= g_sim.end) {
            break;              /* .bsc line 1449: pass deadline         */
        }
        n = (uint8_t)(k + g_sim.turn);
        if (n > 3) {
            n = (uint8_t)(n - 4);
        }
        i = (uint8_t)(n * 2 + g_sim.parity);

        if (g_abms[i].alive) {
            steps = (int32_t)g_sim.clock - g_abms[i].lastTick;
            if (steps < 1) {
                steps = 1;
            }
            if (steps > 4) {
                steps = 4;
            }
            g_abms[i].lastTick = (int16_t)g_sim.clock;

            ox = g_abms[i].x;
            oy = g_abms[i].y;
            /* .bsc 8.8 motion: r += v*steps; p += r\256; r -= (r\256)*256.
             * C division truncates like BASIC \, so the remainder keeps
             * its sign. */
            {
                int32_t r = g_abms[i].rx + (int32_t)g_abms[i].vx * steps;
                int32_t q = r / 256;
                g_abms[i].x = (int16_t)(g_abms[i].x + q);
                g_abms[i].rx = (int16_t)(r - q * 256);
                r = g_abms[i].ry + (int32_t)g_abms[i].vy * steps;
                q = r / 256;
                g_abms[i].y = (int16_t)(g_abms[i].y + q);
                g_abms[i].ry = (int16_t)(r - q * 256);
            }
            nx = g_abms[i].x;
            ny = g_abms[i].y;

            /* Allow for fixed-point rounding near the target. */
            ymin = oy - 6;
            ymax = ny + 6;
            if (ny < oy) {
                ymin = ny - 6;
                ymax = oy + 6;
            }

            /* The .bsc default path is the segment projection test; the
             * fixed-crossing shortcut was opt-in Stage 2 and is not
             * ported (the fallback always runs). */
            hit = 0;
            vx = nx - ox;
            vy = ny - oy;
            len2 = vx * vx + vy * vy;
            dy = g_abms[i].ty;
            if (dy >= ymin && dy <= ymax) {
                wx = g_abms[i].tx - ox;
                wy = dy - oy;
                if (len2 == 0) {
                    dx = wx;
                    dy = wy;
                    if (dx * dx + dy * dy <= 36) {
                        hit = 1;
                    }
                } else {
                    dot = wx * vx + wy * vy;
                    t4 = 0;
                    if (dot > 0) {
                        if (dot > len2) {
                            t4 = 64;
                        } else {
                            t4 = dot * 64 / len2;   /* both positive    */
                        }
                    }
                    cx = ox + vx * t4 / 64;
                    cy = oy + vy * t4 / 64;
                    dx = g_abms[i].tx - cx;
                    dy = g_abms[i].ty - cy;
                    if (dx * dx + dy * dy <= 36) {
                        hit = 1;
                    }
                }
            }

            if (hit) {
                entities_create_explosion(g_abms[i].tx, g_abms[i].ty);
                if (g_expNew >= 0) {
                    g_explosions[g_expNew].hadTarget = 1;
                    g_explosions[g_expNew].tx = (int16_t)nx;
                    g_explosions[g_expNew].ty = (int16_t)ny;
                }
                g_abms[i].alive = 0;
                g_abmActive -= 1;
                clear_abm_trail(i);
                park_abm(i);
            }

            if (g_abms[i].alive) {
                ix = g_abms[i].x;
                iy = g_abms[i].y;
                if (ix != g_abms[i].drawnX || iy != g_abms[i].drawnY) {
                    if (g_abms[i].drawnY >= 20 && iy >= 20) {
                        neoGfxColour(g_colorAbm);
                        neoGfxSolid(0);
                        neoDrawLine(g_abms[i].drawnX, g_abms[i].drawnY,
                                    ix, iy);
                    } else {
                        if (g_abms[i].drawnY >= 20 || iy >= 20) {
                            render_draw_trail_segment(
                                g_abms[i].drawnX, g_abms[i].drawnY,
                                ix, iy, 3);
                        }
                    }
                    /* ABMs launch from the mound itself: the trail's
                     * first segments cross the dome art. */
                    render_mound_repaint(g_abms[i].drawnX,
                                         g_abms[i].drawnY, ix, iy);
                    g_abms[i].drawnX = ix;
                    g_abms[i].drawnY = iy;
                }
            }

        }
    }
}

/* MC_DEBUG event recording: append " <frame><type><slot>" to the shared
 * event string.  Harnesses print it; the .bsc oracles build the same
 * stream from their own procs. */
#ifdef MC_DEBUG
static void dbg_note(uint8_t type, uint8_t slot)
{
    char one[10];
    sprintf(one, " %u%c%u", (unsigned)(g_sim.clock / 4), type, (unsigned)slot);
    if (strlen(g_dbgEvents) + strlen(one) < sizeof(g_dbgEvents)) {
        strcat(g_dbgEvents, one);
    }
}
#else
#define dbg_note(type, slot) ((void)0)
#endif

/* ------------------------------------------------------------------ */
/* Enemy slot helpers (.bsc Park.Enemy / Add.Enemy.Vertex / Add.Enemy)  */
/* ------------------------------------------------------------------ */

/* .bsc Park.Enemy (lines 579-584). */
static void park_enemy(uint8_t n)
{
    g_enemies[n].drawnX = -999;
    g_enemies[n].drawnY = -999;
    g_enemies[n].drawnImg = -1;
    g_enemies[n].dodgeDir = 0;
    /* Smart missiles ride sprite slot 3+n (see Update.Enemies); hide
     * it whatever the slot was - hiding an unused slot is harmless. */
    neoSpriteHide((uint8_t)(3 + n));
}

/* .bsc Add.Enemy.Vertex (lines 556-577): record a bend point, rejecting
 * duplicates; a full 32-entry history is frozen, not shifted. */
static void add_enemy_vertex(uint8_t n)
{
    uint8_t count = g_enemies[n].vtxN;
    uint8_t duplicate = 0;

    if (count > 0) {
        if (g_enemies[n].vtx[count - 1] == g_enemies[n].x &&
            g_enemies[n].vty[count - 1] == g_enemies[n].y) {
            duplicate = 1;
        }
    }
    if (duplicate == 0 && count < TRAIL_VERTS) {
        g_enemies[n].vtx[count] = g_enemies[n].x;
        g_enemies[n].vty[count] = g_enemies[n].y;
        g_enemies[n].vtxN = (uint8_t)(count + 1);
    }
}

/* .bsc Add.Enemy / Remove.Enemy (lines 594-620) with the zone bucket
 * bookkeeping skipped (no zones in the C port); the enemy.n count is the
 * behaviourally relevant part. */
static void enemy_count_inc(void)
{
    g_enemyN += 1;
}

static void enemy_count_dec(void)
{
    if (g_enemyN > 0) {
        g_enemyN -= 1;
    }
}

/* ------------------------------------------------------------------ */
/* Enemy launch (.bsc Spawn.Enemy body / Split.Enemy)                   */
/* ------------------------------------------------------------------ */

/* Incoming speed per wave, from the arcade's icbm_spd tables (see the
 * game.h note): 8.8 px per 4 cs tick, wave capped at 15.  The .bsc's
 * (90+12w)*64/25 cap-819 formula is superseded. */
static const uint16_t icbmSpdTbl[15] = {
    112, 168, 237, 320, 401, 473, 521, 579,
    613, 627, 636, 641, 646, 648, 651
};

static int16_t enemy_speed(void)
{
    uint8_t w;

    if (g_fullSpeed != 0) {
        return ICBM_SPD_FULL;       /* arcade $5a2e: delay zeroed */
    }
    /* Step speed every 2 waves (1-2, 3-4, ...) to soften ramp-up. */
    w = (uint8_t)((g_wave + 1) / 2);
    if (w > 15) {
        w = 15;
    }
    if (w < 1) {
        w = 1;
    }
    return (int16_t)icbmSpdTbl[w - 1];
}

/* Aim enemy i at its stored target x with the given 8.8 path speed.
 * Same arithmetic as the launch path in .bsc Spawn.Enemy. */
static void enemy_aim_velocity(uint8_t i, int16_t speed)
{
    int32_t dx = (int32_t)g_enemies[i].tx - g_enemies[i].x;
    int32_t dy = (int32_t)GROUND_Y - g_enemies[i].y;
    uint32_t len2 = (uint32_t)(dx * dx + dy * dy);
    uint32_t dS = (len2 == 0) ? 256u : sqrt8_8(len2);
    int32_t t = dx * speed;

    g_enemies[i].vx = (int16_t)scaled_floor(t, dS);
    t = dy * speed;
    g_enemies[i].vy = (int16_t)scaled_floor(t, dS);
    g_enemies[i].rx = 0;
    g_enemies[i].ry = 0;
}

void entities_spawn_enemy_at(uint8_t i, uint8_t kind, uint8_t target,
                             int16_t tx, int16_t x, int16_t y)
{
    int16_t speed = enemy_speed();

    g_enemies[i].x = x;
    g_enemies[i].y = y;
    g_enemies[i].sx = x;
    g_enemies[i].sy = y;
    g_enemies[i].vtxN = 0;
    add_enemy_vertex(i);
    g_enemies[i].kind = kind;
    g_enemies[i].target = target;
    g_enemies[i].tx = tx;
    enemy_aim_velocity(i, speed);    g_enemies[i].drawnX = x;
    g_enemies[i].drawnY = y;
    g_enemies[i].drawnImg = (int16_t)(0x84 + kind);
    g_enemies[i].lastTick = (int16_t)g_sim.clock;
    g_enemies[i].dodgeDir = 0;
    /* .bsc line 1079 sets enemy.zone; zones are not ported. */
    g_enemies[i].alive = 1;
    enemy_count_inc();
}

/* Target helper: fall back to the base (6) when the chosen city is dead. */
/* superseded: both callers now use entities_pick_target (arcade          */
/* SetIcbmTarget logic).                                                   */

/* ------------------------------------------------------------------ */
/* Target selection - ported from the ARCADE's SetIcbmTarget ($5791-    */
/* $580b), replacing the .bsc-derived fallback.  The .bsc  */
/* redirected every missile whose rolled city was already dead to the   */
/* launcher, so later waves piled onto the base and ignored the         */
/* remaining cities.  The arcade instead picks randomly among           */
/* UNTARGETED ALIVE cities, and aims at a silo only when no untargeted  */
/* city is left - or once its per-wave cap is reached:                  */
/*                                                                      */
/*   destroyed-this-wave + currently-targeted-live cities >= 3          */
/*     -> aim at a silo (so a wave never destroys more than 3 cities)   */
/*                                                                      */
/* Adaptation to our layout: the arcade has three silos, we have one    */
/* base (target 6).  When everything alive is already targeted the      */
/* arcade picks any of its 9 ground targets alive or dead; bombing      */
/* rubble only wastes the missile here, so the port picks a random      */
/* ALIVE target - documented deviation.                                 */
/* ------------------------------------------------------------------ */

/* Pick a random set bit of the mask (mask != 0). */
uint8_t entities_pick_rnd_bit(uint8_t mask)
{
    uint8_t count = 0;
    uint8_t n;
    uint8_t pick;

    for (n = 0; n < 8; ++n) {
        if ((mask & (1u << n)) != 0) {
            count += 1;
        }
    }
    pick = (uint8_t)(rand() % count);
    for (n = 0; n < 8; ++n) {
        if ((mask & (1u << n)) != 0) {
            if (pick == 0) {
                return n;
            }
            pick = (uint8_t)(pick - 1);
        }
    }
    return 0;                       /* unreachable */
}

uint8_t entities_pick_target(void)
{
    uint8_t targ = 0;        /* cities aimed at by in-flight missiles */
    uint8_t baseTarg = 0;
    uint8_t live = 0;        /* alive cities                          */
    uint8_t untarg;
    uint8_t targLive = 0;
    uint8_t n;
    uint8_t t;

    for (n = 0; n < MAX_ENEMIES; ++n) {
        if (g_enemies[n].alive == 0) {
            continue;
        }
        t = g_enemies[n].target;
        if (t < CITY_COUNT) {
            targ = (uint8_t)(targ | (1u << t));
        } else {
            baseTarg = 1;
        }
    }
    for (n = 0; n < CITY_COUNT; ++n) {
        if (g_cityAlive[n] != 0) {
            live = (uint8_t)(live | (1u << n));
            if ((targ & (1u << n)) != 0) {
                targLive += 1;
            }
        }
    }
    untarg = (uint8_t)(live & (uint8_t)~targ);

    if ((uint8_t)(g_citiesDestroyedWave + targLive) >= 3) {
        /* The wave's city quota is spent: aim at the base (the arcade's
         * silo); if the base is already targeted, double up on an
         * already-targeted city. */
        if (baseTarg == 0) {
            return CITY_COUNT;
        }
        if ((targ & live) != 0) {
            return entities_pick_rnd_bit((uint8_t)(targ & live));
        }
    } else {
        if (untarg != 0) {
            return entities_pick_rnd_bit(untarg);
        }
        if (baseTarg == 0) {
            return CITY_COUNT;
        }
    }
    /* Everything alive is already targeted: pick a random alive target
     * (cities; the base is targeted in every path that reaches this). */
    if (live == 0) {
        return CITY_COUNT;
    }
    return entities_pick_rnd_bit(live);
}

/* Create one attack (ICBM or smart bomb): first free slot, arcade
 * SetIcbmTarget target logic, random X with the arcade's no-duplicate
 * start rule ($56f3-$5703).  Returns 1 on success, 0 when no slot. */
static uint8_t create_attack(uint8_t kind)
{
    uint8_t i;
    uint8_t j;
    uint8_t dup;
    uint8_t t;
    int16_t tx;
    int16_t x;

    for (i = 0; i < MAX_ENEMIES; ++i) {
        if (g_enemies[i].alive != 0) {
            continue;
        }
        x = (int16_t)(rand() % 320);
        dup = 1;
        while (dup != 0) {
            dup = 0;
            for (j = 0; j < MAX_ENEMIES; ++j) {
                if (g_enemies[j].alive != 0 && g_enemies[j].sx == x) {
                    dup = 1;
                    break;
                }
            }
            if (dup != 0) {
                x = (int16_t)(rand() % 320);
            }
        }
        t = entities_pick_target();
        tx = (t < 6) ? g_cityX[t] : 160;
        entities_spawn_enemy_at(i, kind, t, tx, x, -6);
        if (kind == 0) {
            sfx_enemy_fall((uint16_t)((GROUND_Y + 6) * 1024u /
                                      (uint16_t)g_enemies[i].vy));
        }
        /* Smart bombs get the continuous warble from
         * sfx_smart_bomb_tick() instead of the normal fall whistle. */
        g_waveSpawned += 1;
        return 1;
    }
    return 0;
}

/* Arcade LaunchAttacks ($55fb-$56e1): launches are paced by a height
 * gate, not a fixed timer - nothing launches while the topmost live
 * missile is above the gate line max(180, 202 - 2*wave) (arcade y-up;
 * ours is y-down: 216 - limit).  Low waves trickle, fast waves launch
 * sooner, and the rhythm varies with how each game's missiles fall.
 * Congestion caps ($5613/$5626/$5685) throttle the launch; while both
 * types are pending each launch rolls the arcade's 25% smart-bomb dice
 * ($5661) under its in-flight caps (3 bombs, 5 total live). */
static void spawn_attacks(void)
{
    uint16_t icbmsLeft = (uint16_t)(g_waveToSpawn - g_icbmSpawned);
    uint16_t bombsLeft = (uint16_t)(g_smartToSpawn - g_smartSpawned);
    uint8_t liveIcbms = 0;
    uint8_t liveBombs = 0;
    uint8_t liveAll;
    uint8_t topmost = SCREEN_H;
    uint8_t i;
    uint8_t kind;
    int16_t burst;

    if (icbmsLeft == 0 && bombsLeft == 0) {
        return;
    }

    for (i = 0; i < MAX_ENEMIES; ++i) {
        if (g_enemies[i].alive != 0) {
            if (g_enemies[i].kind == 0) {
                liveIcbms += 1;
            } else {
                liveBombs += 1;
            }
            if (g_enemies[i].y < topmost) {
                topmost = g_enemies[i].y;
            }
        }
    }
    liveAll = (uint8_t)(liveIcbms + liveBombs);

    /* Height gate ($5601). */
    {
        int16_t limit = (int16_t)(202 - 2 * g_wave);

        if (limit < 180) {
            limit = 180;
        }
        if (liveAll > 0 && (int16_t)topmost < (int16_t)(216 - limit)) {
            return;
        }
    }

    /* Congestion: the attack budget ($5613), its ABM-side reduction
     * ($5626), and the LaunchIcbms capacity ($5685), capped 4. */
    burst = (int16_t)(7 - liveIcbms - liveBombs - g_expActive);
    {
        int16_t abmSide = (int16_t)(burst + 12 - g_abmActive - g_expActive);
        int16_t cap = (int16_t)(8 - 2 * liveBombs - liveIcbms);

        if (abmSide < burst) {
            burst = abmSide;
        }
        if (cap < burst) {
            burst = cap;
        }
        if (burst > 4) {
            burst = 4;
        }
    }
    if (burst > (int16_t)(8 - liveAll)) {
        burst = (int16_t)(8 - liveAll);
    }
    if (burst <= 0) {
        return;
    }

    /* One launch per gate opening (the arcade's budget mechanism
     * settles to a single create; the gate then closes until the new
     * missile falls below the line).  $5653: with smart bombs still
     * pending and 5 missiles live, launch nothing at all. */
    if (liveAll >= 5 && bombsLeft > 0) {
        return;
    }

    /* Dice ($5661): 25% smart bomb while both types are pending. */
    if (bombsLeft > 0 && icbmsLeft > 0 && liveBombs < 3 &&
        (rand() & 3) == 0) {
        kind = 2;
    } else if (icbmsLeft > 0) {
        kind = 0;
    } else {
        kind = 2;
    }
    if (create_attack(kind) != 0) {
        if (kind == 0) {
            g_icbmSpawned += 1;
        } else {
            g_smartSpawned += 1;
        }
    }
}

/* .bsc Split.Enemy (lines 1096-1142): three children at the parent's
 * position.  The .bsc aimed each child at (target+1+count*2)%7; the
 * arcade's SplitMirv runs each child through the full SetIcbmTarget
 * selection instead, which is what the port now does. */
static void split_enemy(uint8_t n)
{
    uint8_t i;
    uint8_t count = 0;
    int16_t speed = enemy_speed();
    (void)speed;

    for (i = 0; i < MAX_ENEMIES; ++i) {
        if (g_enemies[i].alive == 0 && count < 3) {
            /* The arcade's SplitMirv runs each child through the full
             * SetIcbmTarget selection ($577a), so children can aim
             * anywhere valid - not at the parent's (target+1+2k) city. */
            uint8_t t = entities_pick_target();
            int16_t tx = (t < 6) ? g_cityX[t] : 160;

            entities_spawn_enemy_at(i, 0, t, tx,
                                    g_enemies[n].x, g_enemies[n].y);
            sfx_enemy_fall((uint16_t)((GROUND_Y - g_enemies[i].y) * 1024u /
                                      (uint16_t)g_enemies[i].vy));
            g_waveSplitSpawned += 1;
            count += 1;
        }
    }
    if (count > 0) {
        dbg_note('S', n);
        g_waveMirvSplit = 1;
    }
}

/* ------------------------------------------------------------------ */
/* Create.Explosion (.bsc lines 1567-1608)                              */
/* ------------------------------------------------------------------ */

void entities_create_explosion(int16_t x, int16_t y)
{
    uint8_t i;
    uint8_t found = 0;
    uint8_t slot;

    g_expNew = -1;
    for (i = 0; i < EXP_SLOTS; ++i) {
        if (found == 0 && g_explosions[i].alive == 0) {
            g_expNew = (int16_t)i;
            found = 1;
        }
    }
    if (found == 0) {
        uint8_t oldest = 0;
        for (i = 1; i < EXP_SLOTS; ++i) {
            if (g_explosions[i].order < g_explosions[oldest].order) {
                oldest = i;
            }
        }
        g_explosions[oldest].alive = 0;
        g_expActive -= 1;
        g_expNew = (int16_t)oldest;
    }
    slot = (uint8_t)g_expNew;
    g_explosions[slot].alive = 1;
    sfx_detonation();               /* every explosion booms once */
    g_explosions[slot].hadTarget = 0;
    g_explosions[slot].tx = x;
    g_explosions[slot].ty = y;
    g_explosions[slot].x = x;
    g_explosions[slot].y = y;
    g_explosions[slot].age = 0;
    g_explosions[slot].radius = g_expRadiiPx[1];   /* arcade seq radius */
    g_explosions[slot].hit = 18;    /* collide band r+5 (the .bsc-era 7 is
                                     * superseded; the radius now carries
                                     * the size) */
    g_explosions[slot].dodge = 18;  /* evade diamond: the arcade's 8-peek
                                     * band at max radius */
    g_explosions[slot].hit2 = (uint16_t)(18 * 18);
    g_explosions[slot].dodge2 = (uint16_t)(18 * 18);
    g_explosions[slot].lastTick = (int16_t)g_sim.clock;
    g_expSerial += 1;
    g_explosions[slot].order = g_expSerial;
    g_expActive += 1;
    /* Nothing to draw yet: the sequence starts at radius 0; the first
     * update paints the disc. */
}

/* ------------------------------------------------------------------ */
/* Enemy trail clearing (.bsc Clear.Enemy.Trail, lines 1852-1918)       */
/* ------------------------------------------------------------------ */

/* Bounding box of the bent (vertex-ring) or straight trail, extended by
 * 1 px and clipped to the play band; clears and restores scenery. */
static void clear_enemy_trail(uint8_t n)
{
    int16_t x1;
    int16_t y1;
    int16_t x2;
    int16_t y2;
    int16_t t;
    int16_t cx;
    int16_t cy;
    uint8_t j;

    if (g_enemies[n].vtxN > 0) {
        x1 = g_enemies[n].vtx[0];
        y1 = g_enemies[n].vty[0];
        x2 = x1;
        y2 = y1;
        cx = g_enemies[n].sx;
        cy = g_enemies[n].sy;
        if (cx == -999) {
            cx = g_enemies[n].vtx[0];
        }
        if (cy == -999) {
            cy = g_enemies[n].vty[0];
        }
        if (cx < x1) {
            x1 = cx;
        }
        if (cx > x2) {
            x2 = cx;
        }
        if (cy < y1) {
            y1 = cy;
        }
        if (cy > y2) {
            y2 = cy;
        }
        for (j = 1; j < g_enemies[n].vtxN; ++j) {
            cx = g_enemies[n].vtx[j];
            cy = g_enemies[n].vty[j];
            if (cx < x1) {
                x1 = cx;
            }
            if (cx > x2) {
                x2 = cx;
            }
            if (cy < y1) {
                y1 = cy;
            }
            if (cy > y2) {
                y2 = cy;
            }
        }
        cx = g_enemies[n].x;
        cy = g_enemies[n].y;
        if (cx < x1) {
            x1 = cx;
        }
        if (cx > x2) {
            x2 = cx;
        }
        if (cy < y1) {
            y1 = cy;
        }
        if (cy > y2) {
            y2 = cy;
        }
    } else {
        x1 = g_enemies[n].sx;
        y1 = g_enemies[n].sy;
        if (x1 == -999) {
            x1 = g_enemies[n].x;
        }
        if (y1 == -999) {
            y1 = g_enemies[n].y;
        }
        x2 = g_enemies[n].x;
        y2 = g_enemies[n].y;
        if (x2 < x1) {
            t = x1; x1 = x2; x2 = t;
        }
        if (y2 < y1) {
            t = y1; y1 = y2; y2 = t;
        }
    }
    x1 = (int16_t)(x1 - 1);
    if (x1 < 0) {
        x1 = 0;
    }
    x2 = (int16_t)(x2 + 1);
    if (x2 > 319) {
        x2 = 319;
    }
    y1 = (int16_t)(y1 - 1);
    if (y1 < 20) {
        y1 = 20;
    }
    y2 = (int16_t)(y2 + 1);
    if (y2 > 239) {
        y2 = 239;
    }
    if (y2 >= 20) {
        neoGfxColour(g_colorBg);
        neoGfxSolid(1);
        neoDrawRect(x1, y1, x2, y2);
        scenery_restore_band(x1, y1, x2, y2);
        entities_request_redraw();
    }
}

/* ------------------------------------------------------------------ */
/* Scoring and city/base side effects                                   */
/* ------------------------------------------------------------------ */

/* .bsc Award.Bonus.Cities (lines 2121-2127). */
void entities_award_bonus_cities(void)
{
    while (g_score >= (int32_t)g_nextBonusAt) {
        g_spareCities += 1;
        g_statusDirty = 1;
        g_nextBonusAt += 10000;
    }
}

/* .bsc Check.Cities (lines 1426-1435) is superseded: the arcade decides
 * game over at wave end ($5d1b), after RebuildCities deploys bonus
 * cities - see game_end_wave in main.c. */

/* .bsc Destroy.City (lines 1404-1413), superseded by the arcade flow:
 * the ROM ($55d6) only clears the city's live bit, decrements the city
 * count and bumps cities_destroyed - bonus cities deploy BETWEEN waves
 * ($5df4: fill randomly chosen destroyed slots, "BONUS CITY" notice),
 * and the game-over decision happens at wave end ($5d1b), after the
 * deployment.  The .bsc's instant spare-city replacement mid-wave is
 * what made kills look like they did not register. */
static void destroy_city(uint8_t n)
{
    g_cityAlive[n] = 0;
    /* Arcade cities_destroyed (wave-scoped): feeds the target
     * selection's 3-cities-per-wave cap. */
    g_citiesDestroyedWave += 1;
    render_refresh_cities();
}

/* .bsc Hit.Base (lines 1415-1424), retuned to the Atari 8-bit model:
 * the missiles loaded in the launcher are lost, and the replacements
 * load when the base is restored (the 15 cs restore window is also the
 * "unable to fire while loading" delay; the fire gate is the empty
 * pad). */
static void hit_base(void)
{
    g_ammoBase = 0;
    g_statusDirty = 1;
    g_baseHitTimer = 15;
    if (g_lowWarned == 0 &&
        (uint8_t)(g_ammoBase + g_ammoReserve) <= AMMO_BASE) {
        g_lowWarned = 1;
        sfx_low_ammo();
    }
    render_draw_base(1);
}

/* .bsc Destroy.Enemy (lines 1368-1386): the zone removal is skipped (no
 * zones in C); everything else is ported. */
void entities_destroy_enemy(uint8_t n)
{
    int32_t pts;

    if (g_enemies[n].alive) {
        dbg_note('K', n);
        g_enemies[n].alive = 0;
        enemy_count_dec();
        clear_enemy_trail(n);
        if (g_enemies[n].kind == 0) {
            pts = 25;
        } else {
            pts = 125;
        }
        g_score += pts * g_multiplier;
        g_statusDirty = 1;
        entities_award_bonus_cities();
        entities_create_explosion(g_enemies[n].x, g_enemies[n].y);
        g_waveResolved += 1;
        park_enemy(n);
    }
}

/* .bsc Impact.Enemy (lines 1388-1402). */
static void impact_enemy(uint8_t n)
{
    int16_t t = g_enemies[n].target;

    dbg_note('I', n);
    sfx_impact();                   /* the long city/base boom */
    g_enemies[n].alive = 0;
    enemy_count_dec();
    clear_enemy_trail(n);
    g_waveResolved += 1;
    /* Park BEFORE the city/base destruction: the crater redraw and its
     * Blit.Cache.Patch must not see this sprite (the head rides sprite
     * slot 3+n).  Park hides the sprite first, so the destroyed-city
     * strip is captured clean. */
    park_enemy(n);
    if (t < 6) {
        if (g_cityAlive[t]) {
            destroy_city((uint8_t)t);
        }
    } else {
        hit_base();
    }
    entities_create_explosion(g_enemies[n].x, (int16_t)(GROUND_Y - 4));
}

/* ------------------------------------------------------------------ */
/* Smart-missile dodge - ported from the ORIGINAL ARCADE (rev 3 ROM,    */
/* $630d-$64cf at 6502disassembly.com/va-missile-command), replacing    */
/* the .bsc Dodge.Enemy reversal after playtest.                        */
/*                                                                      */
/* Deviations, all documented: the arcade peeks framebuffer pixels      */
/* around the bomb to detect explosions; the port tests the explosion   */
/* slots geometrically over the same 8-point diamond (the pixel peeks   */
/* also fire on missile heads and the ABM target 'X' - charming         */
/* false positives that are not ported).  The evade step applies to a   */
/* whole update batch (1-4 ticks); the arcade applies one step per      */
/* 60 Hz frame and re-aims each frame - the port re-aims per batch,     */
/* which is the same at one batch per frame.                            */
/*                                                                      */
/* Everything else is verbatim: the 16-direction evade table (exact     */
/* 8.8 cos/sin of 22.5-degree steps), the quadrant-mask probe (+/-9     */
/* angles), the single-bit fallback (+/-4 in 8-dir space), the wave<9   */
/* never-dodge-upward rule, and the edge/ground no-dodge bands.         */
/*                                                                      */
/* Direction indices are the arcade's Y-up scheme: 0 = up, 4 = left,    */
/* 8 = down, 12 = right, step 22.5 degrees counter-clockwise.           */
/* ------------------------------------------------------------------ */

static const int16_t evadeDx[16] = {      /* 8.8 X increment            */
    0, -98, -180, -236, -256, -236, -180, -98,
    0, 98, 180, 236, 256, 236, 180, 98
};
static const int16_t evadeDyUp[16] = {    /* 8.8 Y increment, Y-up      */
    256, 236, 180, 98, 0, -98, -180, -236,
    -256, -236, -180, -98, 0, 98, 180, 236
};
static const uint8_t evadeMask[16] = {    /* quadrant masks by dir      */
    0x83, 0x87, 0x07, 0x0f, 0x0e, 0x1e, 0x1c, 0x3c,
    0x38, 0x78, 0x70, 0xf0, 0xe0, 0xe1, 0xc1, 0xc3
};
/* Peek points on the arcade's diamond, our Y-down order:
 * bit0 up, 1 up-left, 2 left, 3 down-left, 4 down, 5 down-right,
 * 6 right, 7 up-right. */
static const int8_t peekX[8] = { 0, -6, -8, -6, 0, 6, 8, 6 };
static const int8_t peekY[8] = { -8, -6, 0, 6, 8, 6, 0, -6 };
/* Slope-band thresholds, 8.8 dy/dx: .198, .669, 1.497, 5.024. */
static const int32_t slopeThr[4] = { 50, 171, 383, 1286 };

/* Per-call dodge override, consumed by the movement block immediately
 * after dodge_enemy returns (strictly sequential in the update loop).
 * dodgeOn is cleared per enemy before the dodge call. */
static uint8_t dodgeOn;
static int16_t dodgeDx;               /* 8.8 per-tick evade step       */
static int16_t dodgeDy;

static void dodge_enemy(uint8_t n)
{
    uint8_t prox = 0;
    uint8_t b;
    uint8_t j;
    uint8_t dir;
    uint8_t y;
    uint8_t x;
    uint8_t counter;
    int32_t ax;
    int32_t ay;
    int32_t ex;
    int32_t ey;
    int32_t slope;
    int32_t vx;
    uint8_t band;
    Enemy *e = &g_enemies[n];

    /* DoEvasiveMove's bounds: within 8 px of the screen sides, within
     * 25 px of the top, or within 45 px of the ground (arcade scale
     * 231 -> our 240/200 ground), take the direct path. */
    if (e->x <= 8 || e->x >= 312 || e->y <= 24 ||
        e->y > GROUND_Y - 45) {
        return;
    }

    /* ScanForExpl: eight peek points on the diamond.  An explosion
     * obstructs a peek point when the point is inside its drawn disc.
     *
     * Perf note (high waves): this scan runs per smart bomb per batch,
     * so it is structured blast-outer with a cheap axis reject before
     * any multiply - the diamond spans +-8 px, so a blast farther than
     * radius+8 on either axis cannot touch a peek.  With N blasts this
     * costs N compares instead of 8*N full distance tests (the old
     * peek-outer form multiplied 8*EXP_SLOTS times per bomb per batch
     * and showed up as frame jerk with several bombs in flight). */
    if (g_expActive > 0) {
        for (j = 0; j < EXP_SLOTS; ++j) {
            int32_t lim;
            int32_t r2;

            if (g_explosions[j].alive == 0) {
                continue;
            }
            ex = g_explosions[j].x - e->x;
            ey = g_explosions[j].y - e->y;
            lim = (int32_t)g_explosions[j].radius + 8;
            if (ex > lim || ex < -lim || ey > lim || ey < -lim) {
                continue;
            }
            r2 = (int32_t)g_explosions[j].radius;
            r2 = r2 * r2;
            for (b = 0; b < 8; ++b) {
                int32_t ddx = (int32_t)peekX[b] - ex;
                int32_t ddy = (int32_t)peekY[b] - ey;
                int32_t d2 = ddx * ddx + ddy * ddy;

                if (d2 <= r2 && (prox & (uint8_t)(1u << b)) == 0) {
                    prox |= (uint8_t)(1u << b);
                }
            }
        }
    }
    if (prox == 0x00) {
        return;                     /* clear sky: move like a missile */
    }
    if (prox == 0xff) {
        return;                     /* surrounded: make a run for it */
    }
    if (g_wave < 9) {
        prox |= 0x01;               /* never dodge upward before wave 9 */
    }

    /* CalcDesiredDir: slope band of the direct path to the target.
     * The velocity vector points at the target (straight-line motion),
     * so the slope is |vy|/|vx|; band 4 = near vertical. */
    vx = e->vx;
    ax = (vx < 0) ? -vx : vx;
    ay = (e->vy < 0) ? -e->vy : e->vy;
    if (ax == 0) {
        band = 4;                   /* vertical drop */
    } else {
        slope = ay * 256 / ax;
        band = 0;
        for (j = 4; j >= 1; --j) {
            if (slope >= slopeThr[j - 1]) {
                band = (uint8_t)j;
                break;
            }
        }
    }
    /* Sign quadrant (target below): down-right is 12-band, down-left
     * is 4+band, straight down is 8. */
    if (vx == 0) {
        dir = 8;
    } else if (vx > 0) {
        dir = (uint8_t)(12 - band);
    } else {
        dir = (uint8_t)(4 + band);
    }

    /* CalcEvasiveMove1: probe +/-9 angles, testing quadrant masks;
     * Y walks counter-clockwise (decreasing), X clockwise. */
    y = dir;
    x = dir;
    counter = 8;
    for (;;) {
        if ((prox & evadeMask[y]) == 0) {
            dir = y;
            goto chosen;
        }
        if ((prox & evadeMask[x]) == 0) {
            dir = x;
            goto chosen;
        }
        if (counter == 0) {
            break;
        }
        counter -= 1;
        y = (uint8_t)((y + 15) & 15);
        x = (uint8_t)((x + 1) & 15);
    }

    /* CalcEvasiveMove2: single-bit probe in 8-dir space, result
     * doubled back to 16-dir. */
    y = (uint8_t)(dir >> 1);
    x = y;
    counter = 4;
    for (;;) {
        if ((prox & (uint8_t)(1u << y)) == 0) {
            dir = (uint8_t)(y << 1);
            goto chosen;
        }
        if ((prox & (uint8_t)(1u << x)) == 0) {
            dir = (uint8_t)(x << 1);
            goto chosen;
        }
        if (counter == 0) {
            return;                 /* NoEvade: direct move */
        }
        counter -= 1;
        y = (uint8_t)((y + 7) & 7);
        x = (uint8_t)((x + 1) & 7);
    }

chosen:
    /* DoEvasiveMove: the evade step replaces the normal movement for
     * this batch.  Our Y grows downward, so the arcade's Y-up
     * increment is negated.  The arcade's evade move is 1 px per
     * gated move - the same rate as the bomb's normal motion - so the
     * unit-direction step is scaled by the bomb's current speed. */
    {
        int32_t spd8 = sqrt8_8((uint32_t)((int32_t)g_enemies[n].vx *
                                          g_enemies[n].vx +
                                          (int32_t)g_enemies[n].vy *
                                          g_enemies[n].vy)) >> 8;
        dodgeDx = (int16_t)((evadeDx[dir] * spd8) >> 8);
        dodgeDy = (int16_t)-((evadeDyUp[dir] * spd8) >> 8);
    }
    dodgeOn = 1;
}

/* ------------------------------------------------------------------ */
/* Update.Enemies (.bsc lines 1259-1366, default path)                  */
/* ------------------------------------------------------------------ */

void entities_update_enemies(void)
{
    uint8_t k;
    uint8_t i;

    /* Arcade full-speed rule (CheckWaveDone $5a1e-$5a38): once the
     * player has no unfired ABMs, no in-flight ABMs and no explosions,
     * the movement delay zeroes and everything moves at 1 px per frame
     * until the wave ends.  The flag is cleared at wave start. */
    {
        uint8_t fs = (uint8_t)(g_abmActive == 0 && g_expActive == 0 &&
                               g_ammoBase == 0 && g_ammoReserve == 0);
        if (fs != g_fullSpeed) {
            g_fullSpeed = fs;
            if (fs != 0) {
                for (i = 0; i < MAX_ENEMIES; ++i) {
                    if (g_enemies[i].alive) {
                        enemy_aim_velocity(i, ICBM_SPD_FULL);
                    }
                }
            }
        }
    }

    spawn_attacks();

    /* Half the slots per frame; last(i) keeps the missed ticks.  Movement
     * is deliberately NOT gated by sim.end (.bsc lines 1268-1271). */
    for (k = 0; k < 4; ++k) {
        uint8_t n;
        uint8_t i;
        int32_t steps;
        int16_t c;
        int16_t ix;
        int16_t iy;

        n = (uint8_t)(k + g_sim.turn);
        if (n > 3) {
            n = (uint8_t)(n - 4);
        }
        i = (uint8_t)(n * 2 + g_sim.parity);

        if (g_enemies[i].alive) {
            steps = (int32_t)g_sim.clock - g_enemies[i].lastTick;
            if (steps < 1) {
                steps = 1;
            }
            if (steps > 4) {
                steps = 4;
            }
            g_enemies[i].lastTick = (int16_t)g_sim.clock;

            dodgeOn = 0;
            if (g_enemies[i].kind == 2) {
                dodge_enemy(i);
            }

            if (dodgeOn) {
                /* Arcade evade step: replaces the velocity movement
                 * for this batch (the bomb re-aims next batch). */
                int32_t rv = g_enemies[i].rx + (int32_t)dodgeDx * steps;
                int32_t q = rv / 256;
                g_enemies[i].x = (int16_t)(g_enemies[i].x + q);
                g_enemies[i].rx = (int16_t)(rv - q * 256);
                rv = g_enemies[i].ry + (int32_t)dodgeDy * steps;
                q = rv / 256;
                g_enemies[i].y = (int16_t)(g_enemies[i].y + q);
                g_enemies[i].ry = (int16_t)(rv - q * 256);
            } else {
                int32_t rv = g_enemies[i].rx + (int32_t)g_enemies[i].vx * steps;
                int32_t q = rv / 256;
                g_enemies[i].x = (int16_t)(g_enemies[i].x + q);
                g_enemies[i].rx = (int16_t)(rv - q * 256);
                rv = g_enemies[i].ry + (int32_t)g_enemies[i].vy * steps;
                q = rv / 256;
                g_enemies[i].y = (int16_t)(g_enemies[i].y + q);
                g_enemies[i].ry = (int16_t)(rv - q * 256);
            }

            if (g_enemies[i].x < 4) {
                g_enemies[i].x = 4;
                if (g_enemies[i].vx < 0) {
                    g_enemies[i].vx = (int16_t)-g_enemies[i].vx;
                    if (g_enemies[i].kind != 2) {
                        add_enemy_vertex(i);    /* smarts paint no trail */
                    }
                }
            }
            if (g_enemies[i].x > 316) {
                g_enemies[i].x = 316;
                if (g_enemies[i].vx > 0) {
                    g_enemies[i].vx = (int16_t)-g_enemies[i].vx;
                    if (g_enemies[i].kind != 2) {
                        add_enemy_vertex(i);
                    }
                }
            }
            /* .bsc lines 1314-1320 re-bucket the zone here; zones are not
             * ported, so this is a no-op in C. */

            /* Default collision: explosion hits are tested from
             * Update.Explosions; ground impact here. */
            if (g_enemies[i].y >= GROUND_Y) {
                impact_enemy(i);
            }

            if (g_enemies[i].alive) {
                ix = g_enemies[i].x;
                iy = g_enemies[i].y;
                if (ix != g_enemies[i].drawnX || iy != g_enemies[i].drawnY) {
                    /* Incoming trail colour follows the wave scheme
                     * (the arcade's ICBM column). */
                    c = g_colorTrail;
                    /* Smart bombs fly clean: the arcade shows only the
                     * half-diamond marker, no trail line. */
                    if (g_enemies[i].kind != 2) {
                        if (g_enemies[i].drawnY >= 20 && iy >= 20) {
                            neoGfxColour((uint8_t)c);
                            neoGfxSolid(0);
                            neoDrawLine(g_enemies[i].drawnX, g_enemies[i].drawnY,
                                        ix, iy);
                        } else {
                            if (g_enemies[i].drawnY >= 20 || iy >= 20) {
                                render_draw_trail_segment(
                                    g_enemies[i].drawnX, g_enemies[i].drawnY,
                                    ix, iy, (uint8_t)c);
                            }
                        }
                    }
                    /* The mound is draw-layer pixels now; a trail
                     * crossing it would scar the dome art. */
                    render_mound_repaint(g_enemies[i].drawnX,
                                         g_enemies[i].drawnY, ix, iy);
                    g_enemies[i].drawnX = ix;
                    g_enemies[i].drawnY = iy;
                }
                /* Smart missile head rides a sprite (Phase 11: the
                 * .bsc optimization dropped the old sprite version's
                 * head sprite for a plain line; the arcade marker is
                 * the magenta half-diamond $90).  Smart bombs paint
                 * no trail at all - the arcade shows only the marker
                 * (the incremental segment above and the Redraw.
                 * Dynamic polyline both skip kind 2). */
                if (g_enemies[i].kind == 2) {
                    neoSpriteSet((uint8_t)(3 + i), ix, iy,
                                 IMG_SMART, 0, NEO_ANCHOR_C);
                }
                if (g_wave >= 2 && g_waveMirvSplit == 0 &&
                    g_enemies[i].kind == 0) {
                    if (iy >= 100 && iy < 160 && g_enemyN <= 6) {
                        split_enemy(i);
                    }
                }
            }

        }
    }

    /* Keep the smart-bomb warble active while any smart bomb lives. */
    {
        uint8_t anySmart = 0;
        for (i = 0; i < MAX_ENEMIES; ++i) {
            if (g_enemies[i].alive && g_enemies[i].kind != 0) {
                anySmart = 1;
                break;
            }
        }
        sfx_smart_bomb_tick(anySmart);
    }
}

/* ------------------------------------------------------------------ */
/* Explosion radius sequence - ported from the arcade's expl_radii_tbl  */
/* ($54b7, rev 3): radius 0,0,2,3,4,...,13,13,12,...,1,0, walked once   */
/* per explosion update ($546f), 28 steps ($1b) per blast.  Every 5th   */
/* update, so 140 frames = 2.33 s native.  Radii are playfield-scaled   */
/* x1.2 (our screen vs the arcade's 256x231) so px sizes and times      */
/* match.                                                               */
/* ------------------------------------------------------------------ */

#define EXP_SEQ_END 27

const uint8_t g_expRadiiPx[EXP_SEQ_END + 2] = {
    0, 0, 2, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 16,
    16, 14, 12, 11, 10, 8, 7, 6, 5, 4, 2, 1, 0, 0, 0
};

/* .bsc Park.Explosion (line 658). */
static void park_explosion(uint8_t i)
{
    (void)i;                        /* the blast sprite hides at expiry */
}
/* ------------------------------------------------------------------ */
/* Explosion-centric collision (.bsc Explosion.Hit.Enemies, 1980-2005)  */
/* ------------------------------------------------------------------ */

/* Ground-level explosions (city/base impacts) cannot hit anything; the
 * benchmark bypass in .bsc is not ported. */
static void flyer_kill(uint8_t n);

static void explosion_hit_enemies(uint8_t j)
{
    uint8_t e;
    uint8_t skip = 0;
    int32_t dx;
    int32_t dy;
    int32_t d2;
    int16_t h;
    uint16_t h2;
    int16_t ex;
    int16_t ey;

    if (g_explosions[j].y >= GROUND_Y - 6) {
        skip = 1;
    }
    if (skip == 0) {
        Flyer *fj;
        uint8_t fi;

        h = (int16_t)g_explosions[j].hit;
        h2 = g_explosions[j].hit2;
        ex = g_explosions[j].x;
        ey = g_explosions[j].y;
        for (e = 0; e < MAX_ENEMIES; ++e) {
            if (g_enemies[e].alive) {
                dx = (int32_t)g_enemies[e].x - ex;
                if (dx >= -h && dx <= h) {
                    dy = (int32_t)g_enemies[e].y - ey;
                    if (dy < -(int32_t)h || dy > (int32_t)h) {
                        continue;
                    }
                    d2 = dx * dx + dy * dy;
                    if (d2 <= (int32_t)h2) {
                        entities_destroy_enemy(e);
                    }
                }
            }
        }
        /* The jet and saucer die by the same blast radius. */
        for (fi = 0; fi < FLYER_COUNT; ++fi) {
            fj = &g_flyers[fi];
            if (fj->alive) {
                dx = (int32_t)fj->x - ex;
                if (dx >= -h && dx <= h) {
                    dy = (int32_t)fj->y - ey;
                    if (dy < -(int32_t)h || dy > (int32_t)h) {
                        continue;
                    }
                    d2 = dx * dx + dy * dy;
                    if (d2 <= (int32_t)h2) {
                        flyer_kill(fi);
                    }
                }
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Flying jet and saucer (Phase 11 enhancement, not in the .bsc)        */
/*                                                                      */
/* Each wave from wave 2 can schedule a jet (50%) and a saucer (25%).    */
/* They cross at a fixed altitude in a random direction; at a random     */
/* point they drop one MIRV (an ordinary kind-0 enemy, which later       */
/* splits into 3 via the proven wave-2 path) unless shot down first.     */
/* Rendering uses firmware sprite slots 1 and 2 with bank images $8E    */
/* and $8F, so no deferred-repaint bookkeeping is needed.               */
/* ------------------------------------------------------------------ */

Flyer     g_flyers[FLYER_COUNT];
uint16_t  g_wavePlaneSpawned;

void entities_flyers_reset(void)
{
    uint8_t i;

    for (i = 0; i < FLYER_COUNT; ++i) {
        g_flyers[i].alive = 0;
        g_flyers[i].dropped = 0;
        g_flyers[i].delay = 0;
        neoSpriteHide((uint8_t)(1 + i));    /* sprite slots 1 and 2 */
    }
    g_wavePlaneSpawned = 0;
}

/* Per-wave schedule: jet 50%, saucer 25%, both from wave 2, spawning
 * after a random delay so they do not always arrive at the wave start. */
void entities_flyers_schedule(void)
{
    uint8_t i;

    g_wavePlaneSpawned = 0;
    for (i = 0; i < FLYER_COUNT; ++i) {
        g_flyers[i].alive = 0;
        g_flyers[i].dropped = 0;
        neoSpriteHide((uint8_t)(1 + i));
    }
    g_flyers[FLYER_JET].delay =
        (g_wave >= 2 && (rand() & 1) == 0)
            ? (uint16_t)(20 + rand() % 100) : 0;
    g_flyers[FLYER_SAUCER].delay =
        (g_wave >= 2 && (rand() & 3) == 0)
            ? (uint16_t)(30 + rand() % 130) : 0;
}

/* Spawn one flyer: random direction and altitude, random drop point. */
static void flyer_spawn(uint8_t n)
{
    Flyer *f = &g_flyers[n];

    f->dir = (uint8_t)(rand() & 1);
    if (f->dir == 0) {
        f->x = 8;
    } else {
        f->x = 312;
    }
    f->dropX = (int16_t)(40 + rand() % 240);
    /* Jet below, saucer above; both inside the no-trail sky band
     * (trails skip y < 20) and clear of the wave text row. */
    f->y = (n == FLYER_JET) ? (int16_t)(56 + rand() % 24)
                            : (int16_t)(26 + rand() % 12);
    f->alive = 1;
    f->dropped = 0;
    f->rem = 0;
    neoSpriteSet((uint8_t)(1 + n), f->x, f->y,
                 (uint8_t)((n == FLYER_JET) ? IMG_JET : IMG_SAUCER),
                 f->dir,                       /* flip for right-to-left */
                 NEO_ANCHOR_C);
}

/* A flyer releases its MIRV: an ordinary kind-0 enemy falling from the
 * flyer's position.  It counts against the wave-end threshold so the
 * wave cannot finish while the MIRV (or its later splits) are live. */
static void flyer_drop_mirv(uint8_t n)
{
    Flyer *f = &g_flyers[n];
    uint8_t i;
    uint8_t t;
    int16_t tx;

    for (i = 0; i < MAX_ENEMIES; ++i) {
        if (g_enemies[i].alive == 0) {
            t = entities_pick_target();
            tx = (t < 6) ? g_cityX[t] : 160;
            entities_spawn_enemy_at(i, 0, t, tx, f->x, f->y);
            sfx_enemy_fall((uint16_t)((GROUND_Y - f->y) * 1024u /
                                      (uint16_t)g_enemies[i].vy));
            g_wavePlaneSpawned += 1;
            f->dropped = 1;
            return;
        }
    }
    /* No free enemy slot: keep the MIRV armed and re-aim the drop
     * point 24 px further along the flight path so it retries within
     * a second or two - a busy board must not cost the drop. */
    f->dropX = (f->dir == 0) ? (int16_t)(f->x + 24)
                             : (int16_t)(f->x - 24);
}

/* Explosion kill: 100 x multiplier (same for jet and saucer), the same
 * boom chain as Destroy.Enemy.  Called from explosion_hit_enemies with
 * the explosion's hit radius already computed. */
static void flyer_kill(uint8_t n)
{
    Flyer *f = &g_flyers[n];

    f->alive = 0;
    neoSpriteHide((uint8_t)(1 + n));
    g_score += 100 * g_multiplier;
    g_statusDirty = 1;
    entities_award_bonus_cities();
    entities_create_explosion(f->x, f->y);
}

void entities_update_flyers(void)
{
    uint8_t i;

    for (i = 0; i < FLYER_COUNT; ++i) {
        Flyer *f = &g_flyers[i];

        if (f->alive == 0) {
            if (f->delay > 0) {
                f->delay -= 1;
                if (f->delay == 0) {
                    flyer_spawn(i);
                }
            }
            continue;
        }

        /* 1.5 px per cycle: accumulate the 8.8 remainder and take the
         * whole pixels each pass (25% slower than the original 2 px).
         * rem stays in 0..255 after the shift. */
        f->rem = (int16_t)(f->rem + FLYER_SPEED);
        f->x += (f->dir == 0) ? (int16_t)(f->rem >> 8)
                              : (int16_t)-(f->rem >> 8);
        f->rem = (int16_t)(f->rem & 0xFF);

        /* Drop the MIRV when the pre-aimed point is crossed. */
        if (f->dropped == 0) {
            if ((f->dir == 0 && f->x >= f->dropX) ||
                (f->dir == 1 && f->x <= f->dropX)) {
                flyer_drop_mirv(i);
            }
        }

        if ((f->dir == 0 && f->x > 328) || (f->dir == 1 && f->x < -8)) {
            f->alive = 0;               /* crossed the sky, gone */
            neoSpriteHide((uint8_t)(1 + i));
            continue;
        }
        neoSpriteSet((uint8_t)(1 + i), f->x, f->y,
                     (uint8_t)((i == FLYER_JET) ? IMG_JET : IMG_SAUCER),
                     f->dir, NEO_ANCHOR_C);
    }
    {
        uint8_t anyFlyer = (uint8_t)(g_flyers[FLYER_JET].alive ||
                                     g_flyers[FLYER_SAUCER].alive);
        uint8_t anySmart = 0;
        uint8_t i2;
        for (i2 = 0; i2 < MAX_ENEMIES; ++i2) {
            if (g_enemies[i2].alive && g_enemies[i2].kind != 0) {
                anySmart = 1;
                break;
            }
        }
        sfx_flyer_tick(anyFlyer, anySmart);
    }
}

/* ------------------------------------------------------------------ */
/* Update.Explosions (.bsc lines 2007-2116, default five-parity path)   */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* Blast rendering: see render.c (the arcade's filled octagon via
 * grouped rects).  Expansion repaints the disc at the new radius;
 * shrinking/expiry erases the old disc (exact per-pixel erase) and,
 * for ground blasts, restores the band/cities the rings overlapped. */
void render_blast_fill(int16_t x, int16_t y, int16_t radius, uint8_t colour);

/* Repair what a black erase of the disc radius r at slot i punched:
 * the status strip when the bbox reaches y < 20 (the .bsc's
 * status.dirty, Clear.Explosion.Area line 1935 / Frame line 1968) and
 * the ground band/cities when it reaches the ground strip (the .bsc
 * Restore.Scenery.Band).  Called for both the shrink erase and the
 * expiry erase. */
static void blast_repair_erase(uint8_t i, uint8_t r)
{
    int16_t x1 = (int16_t)(g_explosions[i].x - r - 1);
    int16_t x2 = (int16_t)(g_explosions[i].x + r + 1);
    int16_t y1 = (int16_t)(g_explosions[i].y - r - 1);
    int16_t y2 = (int16_t)(g_explosions[i].y + r + 1);

    if (x1 < 0) {
        x1 = 0;
    }
    if (x2 > 319) {
        x2 = 319;
    }
    if (y1 < 0) {
        y1 = 0;
    }
    if (y2 > 239) {
        y2 = 239;
    }
    if (y1 < 20) {
        g_statusDirty = 1;
    }
    if (y2 >= 190) {
        scenery_restore_band(x1, y1, x2, y2);
    }
}

void entities_update_explosions(void)
{
    uint8_t k;
    uint8_t i;

    /* The arcade's blast schedule (rev 3 $546f area): 4 explosions
     * update per frame in a round-robin over all EXP_SLOTS slots.
     * The .bsc default schedule (i = n*2 + parity, 10 slots) only ever
     * reached slots 0..9 - with the port's arcade EXP_SLOTS = 20 the
     * blasts created in slots 10..19 never advanced and stayed on
     * screen until something else overwrote them (the playtest
     * report).  The cursor advances past every slot actually taken, so
     * the pass deadline can slow the rotation but never skip slots.
     * Radius growth follows the arcade's expl_radii table: the entry
     * index advances once per explosion update, and the drawn band
     * steps from the previous table radius to the new one (paint
     * expanding, erase shrinking).  The per-update radii live in
     * g_expRadiiPx (playfield-scaled). */
    for (k = 0; k < 4; ++k) {
        uint8_t i;
        uint8_t age;

        if (neoGetTimer32() >= g_sim.end) {
            break;              /* .bsc line 2063: pass deadline         */
        }
        i = g_expCursor;
        g_expCursor = (uint8_t)((g_expCursor + 1) % EXP_SLOTS);

        if (g_explosions[i].alive) {
            uint8_t lastr;
            int32_t steps;

            steps = (int32_t)g_sim.clock - g_explosions[i].lastTick;
            if (steps < 1) {
                steps = 1;
            }
            if (steps > 4) {
                steps = 4;
            }
            g_explosions[i].lastTick = (int16_t)g_sim.clock;

            /* The last PAINTED radius (the disc on screen right now).
             * The sequence ends at radius 0, so the expiry erase must
             * use this - erasing with the collapsed end radius would
             * leave the final small disc stuck on screen. */
            lastr = g_explosions[i].radius;

            /* The arcade advances the radius INDEX once per update
             * ($546f); the table ends at index $1b, where the slot
             * expires.  Catch-up re-plays the sequence per tick. */
            age = g_explosions[i].age;
            if (age > EXP_SEQ_END) {
                age = EXP_SEQ_END;
            }
            while (steps > 0 && age < EXP_SEQ_END) {
                int32_t r;

                age += 1;
                r = g_expRadiiPx[age] + 3;
                g_explosions[i].hit = (uint8_t)r;
                g_explosions[i].hit2 = (uint16_t)(r * r);
                r = g_expRadiiPx[age] + 10;
                g_explosions[i].dodge = (uint8_t)r;
                g_explosions[i].dodge2 = (uint16_t)(r * r);
                steps -= 1;
            }
            g_explosions[i].age = age;
            g_explosions[i].radius = g_expRadiiPx[age];

            if (age >= EXP_SEQ_END) {
                g_explosions[i].alive = 0;
                g_expActive -= 1;
                /* Erase the last painted disc exactly (the end of the
                 * sequence has collapsed to radius 0, which would
                 * erase nothing), then repair the status strip and
                 * ground band the erase reached. */
                render_blast_fill(g_explosions[i].x, g_explosions[i].y,
                                  lastr, g_colorBg);
                blast_repair_erase(i, lastr);
                /* The erase punches holes in overlapping trails
                 * and blasts; the deferred pass repaints them. */
                entities_request_redraw();
                park_explosion(i);
            } else {
                /* Blast fill: repaint the disc at the new radius (the
                 * grouped rects are idempotent over the interior, so
                 * expansion and shrink both land correctly).  Compare
                 * against LASTR - the radius that is on screen - NOT
                 * against the just-updated .radius (which equals r
                 * here; comparing against it is always false and made
                 * the whole direct paint path dead code: blasts then
                 * only ever appeared via the deferred redraw pass, at
                 * whatever the current radius was, and never shrank -
                 * the playtest report). */
                uint8_t r = g_expRadiiPx[age];

                if (r != lastr) {
                    if (r < lastr) {
                        /* Shrink: erase the outer band exactly, then
                         * repaint the smaller disc.  The erase punches
                         * holes in the status strip, ground band and
                         * overlapping dynamics - repair and repaint. */
                        render_blast_fill(g_explosions[i].x,
                                          g_explosions[i].y, lastr,
                                          g_colorBg);
                        blast_repair_erase(i, lastr);
                        entities_request_redraw();
                    }
                    if (r > 0) {
                        render_blast_fill(g_explosions[i].x,
                                          g_explosions[i].y, r, 14);
                    }
                }
            }
        }
    }

    /* Collision pass.  The arcade checks collisions only for the set of
     * 4 explosions updated that frame - a performance hack it could
     * afford because its missiles move ~1 px per frame, so a 5-frame
     * window (<= 5 px of travel) cannot skip the 14-px kill band.  The
     * disassembly even documents the consequence: "it's possible for a
     * missile to sneak through an explosion if it's moving quickly."
     * Our missiles move up to 10 px per frame batch (2.5 px/tick x 4
     * batched ticks), so a 5-frame window is up to 50 px - more than
     * double the 21-px kill band - and missiles tunneled through blasts
     * between checks (the user's "shots ignored").  The port therefore
     * checks every alive explosion EVERY frame: the collision pass is
     * pure C (no API calls), so the arcade's performance reason does
     * not apply here. */
    for (i = 0; i < EXP_SLOTS; ++i) {
        if (g_explosions[i].alive) {
            explosion_hit_enemies(i);
        }
    }

    if (g_baseHitTimer > 0) {
        g_baseHitTimer -= 1;
        if (g_baseHitTimer == 0) {
            /* Base restored: the replacement ABMs load now. */
            uint8_t load = (g_ammoReserve >= AMMO_BASE)
                               ? AMMO_BASE : g_ammoReserve;

            g_ammoBase = load;
            g_ammoReserve = (uint8_t)(g_ammoReserve - load);
            g_statusDirty = 1;
            render_draw_base(0);
        }
    }
}

