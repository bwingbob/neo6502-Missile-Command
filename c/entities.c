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
#include "input.h"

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

/* Round-to-nearest square root: the firmware's float32 sqrt rounds to
 * nearest, so the fixed-point stand-in does too (this matters when the
 * exact launch velocity lands within an LSB of an integer). */
static uint32_t isqrt_near(uint32_t n)
{
    uint32_t r = isqrt32(n);

    if (n >= r * r + r + 1) {
        r += 1;
    }
    return r;
}

/* floor(v * 256 / dS) with floor() semantics matching BASIC int(), where
 * dS = round(d*256) is the float sqrt as an 8.8 fixed point (isqrt of
 * len2 << 16; the largest input, len2 = 60944, still fits uint32).  The
 * numerator v*256 stays under 2^31, so plain long division suffices. */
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
/* ------------------------------------------------------------------ */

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
            allowed = 0;
        }
    }

    if (g_ammoBase > 0 && allowed) {
        for (i = 0; i < ABM_SLOTS; ++i) {
            if (found == 0 && g_abms[i].alive == 0) {
                g_abms[i].alive = 1;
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
                dS = (len2 == 0) ? 256u : isqrt_near(len2 << 16);
                t = dx * ABM_VSCALE;
                g_abms[i].vx = (int16_t)scaled_floor(t, dS);
                t = dy * ABM_VSCALE;
                g_abms[i].vy = (int16_t)scaled_floor(t, dS);
                g_abms[i].rx = 0;
                g_abms[i].ry = 0;

                g_ammoBase -= 1;
                g_statusDirty = 1;
                if (g_ammoBase == 0) {
                    if (g_ammoReserve >= 10) {
                        g_ammoBase = 10;
                        g_ammoReserve = (uint8_t)(g_ammoReserve - 10);
                    }
                }
                found = 1;
            }
        }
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
    neoGfxColour(0);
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
                        neoGfxColour(3);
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
                    g_abms[i].drawnX = ix;
                    g_abms[i].drawnY = iy;
                }
            }
            if (g_mousePresent) {
                input_read_mouse();     /* .bsc line 1560 */
            }
        }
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
        entities_clear_explosion_area(oldest);   /* Phase 5b            */
        g_expNew = (int16_t)oldest;
    }
    slot = (uint8_t)g_expNew;
    g_explosions[slot].alive = 1;
    g_explosions[slot].hadTarget = 0;
    g_explosions[slot].tx = x;
    g_explosions[slot].ty = y;
    g_explosions[slot].x = x;
    g_explosions[slot].y = y;
    g_explosions[slot].age = 0;
    g_explosions[slot].radius = 4;
    g_explosions[slot].hit = 7;
    g_explosions[slot].dodge = 14;
    g_explosions[slot].hit2 = 49;
    g_explosions[slot].dodge2 = 196;
    g_explosions[slot].drawn = -1;
    g_explosions[slot].lastTick = (int16_t)g_sim.clock;
    g_expSerial += 1;
    g_explosions[slot].order = g_expSerial;
    g_expActive += 1;
    render_draw_explosion(slot);
}

/* Phase 5c fills entities_update_enemies (.bsc Update.Enemies). */
void entities_update_enemies(void)    { }

/* ------------------------------------------------------------------ */
/* Explosion rendering/clearing (.bsc Draw/Clear.Explosion.Area/Frame)  */
/* ------------------------------------------------------------------ */

/* .bsc Park.Explosion (line 658). */
static void park_explosion(uint8_t i)
{
    g_explosions[i].drawn = -1;
}

/* .bsc Clear.Explosion.Frame (lines 1954-1974): erase the previously
 * drawn ring box; when nothing was drawn, resync exp.drawn instead. */
static void clear_explosion_frame(uint8_t n)
{
    int16_t r = (int16_t)(g_explosions[n].drawn * 4);
    int16_t x1 = (int16_t)(g_explosions[n].x - r);
    int16_t x2 = (int16_t)(g_explosions[n].x + r);
    int16_t y1 = (int16_t)(g_explosions[n].y - r);
    int16_t y2 = (int16_t)(g_explosions[n].y + r);
    int16_t st;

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
    if (x1 <= x2 && y1 <= y2) {
        neoGfxColour(0);
        neoGfxSolid(1);
        neoDrawRect(x1, y1, x2, y2);
        if (y1 < 20) {
            g_statusDirty = 1;
        }
        if (y2 >= 190) {
            scenery_restore_band(x1, y1, x2, y2);
        }
        entities_request_redraw();
    } else {
        st = (int16_t)(g_explosions[n].radius / 4);
        if (st < 1) {
            st = 1;
        }
        g_explosions[n].drawn = st;
    }
}

/* .bsc Clear.Explosion.Area (lines 1920-1952): erase the blast box, then
 * widen it to cover the ABM flight trail when this blast ended one, and
 * restore the scenery over the union. */
void entities_clear_explosion_area(uint8_t n)
{
    int16_t x1 = (int16_t)(g_explosions[n].x - 20);
    int16_t x2 = (int16_t)(g_explosions[n].x + 20);
    int16_t y1 = (int16_t)(g_explosions[n].y - 20);
    int16_t y2 = (int16_t)(g_explosions[n].y + 20);
    int16_t t;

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

    neoGfxColour(0);
    neoGfxSolid(1);
    neoDrawRect(x1, y1, x2, y2);
    if (y1 < 20) {
        g_statusDirty = 1;
    }
    if (g_explosions[n].hadTarget) {
        t = 160;
        if (t < x1) {
            x1 = t;
        }
        if (t > x2) {
            x2 = t;
        }
        t = g_explosions[n].tx;
        if (t < x1) {
            x1 = t;
        }
        if (t > x2) {
            x2 = t;
        }
        t = 196;
        if (t < y1) {
            y1 = t;
        }
        if (t > y2) {
            y2 = t;
        }
        t = g_explosions[n].ty;
        if (t < y1) {
            y1 = t;
        }
        if (t > y2) {
            y2 = t;
        }
    }
    scenery_restore_band(x1, y1, x2, y2);
    entities_request_redraw();
}

/* ------------------------------------------------------------------ */
/* Explosion-centric collision (.bsc Explosion.Hit.Enemies, 1980-2005)  */
/* ------------------------------------------------------------------ */

/* Ground-level explosions (city/base impacts) cannot hit anything; the
 * benchmark bypass in .bsc is not ported. */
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
        h = (int16_t)g_explosions[j].hit;
        h2 = g_explosions[j].hit2;
        ex = g_explosions[j].x;
        ey = g_explosions[j].y;
        for (e = 0; e < MAX_ENEMIES; ++e) {
            if (g_enemies[e].alive) {
                dx = (int32_t)g_enemies[e].x - ex;
                if (dx >= -h && dx <= h) {
                    dy = (int32_t)g_enemies[e].y - ey;
                    d2 = dx * dx + dy * dy;
                    if (d2 <= (int32_t)h2) {
                        entities_destroy_enemy(e);
                        if (g_mousePresent) {
                            input_read_mouse();
                        }
                    }
                }
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Update.Explosions (.bsc lines 2007-2116, default five-parity path)   */
/* ------------------------------------------------------------------ */

void entities_update_explosions(void)
{
    uint8_t k;

    /* The round-robin branch was opt-in Stage 3 and is not ported; the
     * .bsc default is this five-parity schedule. */
    for (k = 0; k < 5; ++k) {
        uint8_t n;
        uint8_t i;
        int32_t steps;
        int32_t r;
        int16_t stage;

        if (neoGetTimer32() >= g_sim.end) {
            break;              /* .bsc line 2063: pass deadline         */
        }
        n = (uint8_t)(k + g_sim.turn5);
        if (n > 4) {
            n = (uint8_t)(n - 5);
        }
        i = (uint8_t)(n * 2 + g_sim.parity);

        if (g_explosions[i].alive) {
            steps = (int32_t)g_sim.clock - g_explosions[i].lastTick;
            if (steps < 1) {
                steps = 1;
            }
            if (steps > 4) {
                steps = 4;
            }
            g_explosions[i].lastTick = (int16_t)g_sim.clock;

            g_explosions[i].age = (uint8_t)(g_explosions[i].age + steps);
            if (g_explosions[i].age <= 10) {
                g_explosions[i].radius = (uint8_t)(4 + g_explosions[i].age);
            } else {
                r = 14 - ((int32_t)g_explosions[i].age - 10) * 5 / 9;
                if (r < 1) {
                    r = 1;
                }
                g_explosions[i].radius = (uint8_t)r;
            }

            r = g_explosions[i].radius + 3;
            g_explosions[i].hit = (uint8_t)r;
            g_explosions[i].hit2 = (uint16_t)(r * r);
            r = g_explosions[i].radius + 10;
            g_explosions[i].dodge = (uint8_t)r;
            g_explosions[i].dodge2 = (uint16_t)(r * r);

            if (g_explosions[i].age > 36) {
                g_explosions[i].alive = 0;
                g_expActive -= 1;
                entities_clear_explosion_area(i);
                park_explosion(i);
            } else {
                stage = (int16_t)(g_explosions[i].radius / 4);
                if (stage < 1) {
                    stage = 1;
                }
                if (stage != g_explosions[i].drawn) {
                    if (stage < g_explosions[i].drawn) {
                        clear_explosion_frame(i);
                    } else {
                        render_draw_explosion(i);
                    }
                }
                explosion_hit_enemies(i);
            }
        }
    }

    if (g_baseHitTimer > 0) {
        g_baseHitTimer -= 1;
        if (g_baseHitTimer == 0) {
            render_draw_base(0);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Destroy.Enemy (.bsc lines 1368-1386) - stub until 5c                 */
/* ------------------------------------------------------------------ */

void entities_destroy_enemy(uint8_t n)
{
    if (g_enemies[n].alive) {
        g_enemies[n].alive = 0;
        g_enemyN -= 1;
    }
}
