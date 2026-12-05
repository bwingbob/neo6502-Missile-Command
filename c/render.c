/*
 * render.c - bitmap rendering for the Missile Command C port.
 *
 * BASIC statement mapping (missile_command.bsc is the source of truth):
 *   rect a,b ink c solid to d,e -> neoGfxColour(c); neoGfxSolid(1); neoDrawRect
 *   line a,b ink c to d,e       -> neoGfxColour(c); neoGfxSolid(0); neoDrawLine
 *   plot ink c to x,y           -> neoGfxColour(c); neoGfxSolid(0); neoDrawPixel
 *   cursor x,y: print "..."     -> neoSetCursor(x,y); printf(...)
 *   sprite 0 image $80 anchor 5 -> neoSpriteSet(0, x, y, 0, 0, 5)
 *
 * Colour and solid are set explicitly for every primitive, matching the
 * per-statement ink/solid modifiers.
 */

#include <stdio.h>

#include "render.h"
#include "scenery.h"
#include "entities.h"
#include "input.h"

/* ------------------------------------------------------------------ */
/* Graphics bank (.bsc line 18: gload "graphics.gfx")                   */
/* ------------------------------------------------------------------ */

void render_load_bank(void)
{
    static uint8_t name[16];
    static const char bank[] = "graphics.gfx";
    uint8_t i;

    for (i = 0; bank[i] != '\0'; ++i) {
        name[i + 1] = (uint8_t)bank[i];
    }
    name[0] = i;

    NEO_SET16(0, (uint16_t)name);
    NEO_SET16(2, 0xFFFF);           /* $FFFF = graphics object memory */
    NEO_CALL(3, 2);                 /* file I/O group 3, function 2   */
    neoWait();
    if (NEO_ERR != 0) {
        printf("GLOAD ERR=%u\n", (unsigned)NEO_ERR);
    }
}

/* ------------------------------------------------------------------ */
/* Sprites (.bsc Init.Sprites, lines 347-352)                           */
/* ------------------------------------------------------------------ */

void render_init_sprites(void)
{
    neoSpritesReset();
    /* The only sprite is the aiming crosshair; everything else is bitmap. */
    neoSpriteSet(0, g_aim.x, g_aim.y, 0, 0, NEO_ANCHOR_C);
    g_aim.drawnX = g_aim.x;
    g_aim.drawnY = g_aim.y;
    g_aim.drawnImg = 0x80;
}

/* ------------------------------------------------------------------ */
/* Background and ridge (.bsc Draw.Background/Draw.Ridge/Ridge.Segment) */
/* ------------------------------------------------------------------ */

void render_draw_background(void)
{
    neoGfxColour(4);                                /* ground fill  */
    neoGfxSolid(1);
    neoDrawRect(0, GROUND_Y, 319, 239);
    neoGfxColour(11);                               /* ground line  */
    neoGfxSolid(0);
    neoDrawLine(0, GROUND_Y, 319, GROUND_Y);
    neoGfxColour(9);                                /* ridge lines  */
    neoDrawLine(0, 200, 40, 196);
    neoDrawLine(40, 196, 80, 200);
    neoDrawLine(120, 200, 160, 196);
    neoDrawLine(160, 196, 200, 200);
    neoDrawLine(240, 200, 280, 196);
    neoDrawLine(280, 196, 319, 200);
}

/* .bsc Ridge.Segment: clip a ridge line to [x1,x2]; used by the scenery
 * restore path, not by the initial draw. */
static void ridge_segment(int16_t xa, int16_t ya, int16_t xb, int16_t yb,
                          int16_t x1, int16_t x2)
{
    int16_t lo = xa;
    int16_t hi = xb;
    int16_t yla;
    int16_t yhi;

    if (x1 > lo) {
        lo = x1;
    }
    if (x2 < hi) {
        hi = x2;
    }
    if (lo <= hi) {
        /* .bsc uses \ (truncate toward zero); same as C integer division. */
        yla = ya + (int16_t)((int32_t)(yb - ya) * (lo - xa) / (xb - xa));
        yhi = ya + (int16_t)((int32_t)(yb - ya) * (hi - xa) / (xb - xa));
        neoGfxColour(9);
        neoGfxSolid(0);
        neoDrawLine(lo, yla, hi, yhi);
    }
}

void render_draw_ridge(int16_t x1, int16_t x2)
{
    ridge_segment(0, 200, 40, 196, x1, x2);
    ridge_segment(40, 196, 80, 200, x1, x2);
    ridge_segment(120, 200, 160, 196, x1, x2);
    ridge_segment(160, 196, 200, 200, x1, x2);
    ridge_segment(240, 200, 280, 196, x1, x2);
    ridge_segment(280, 196, 319, 200, x1, x2);
}

/* ------------------------------------------------------------------ */
/* Cities and base (.bsc Draw.City/Refresh.Cities/Draw.Base)            */
/* ------------------------------------------------------------------ */

void render_draw_city(uint8_t i)
{
    int16_t x = g_cityX[i];

    neoGfxColour(0);                                /* black plinth  */
    neoGfxSolid(1);
    neoDrawRect(x - 8, 194, x + 8, 205);
    neoGfxColour(4);
    neoDrawRect(x - 8, 206, x + 8, 213);
    if (g_cityAlive[i]) {
        neoGfxColour(4);
        neoDrawRect(x - 6, 198, x + 6, 204);
        neoGfxColour(11);
        neoDrawRect(x - 5, 196, x + 5, 197);
        neoGfxColour(3);
        neoDrawRect(x - 4, 200, x - 2, 201);
        neoDrawRect(x + 1, 200, x + 3, 201);
        neoGfxColour(6);
        neoGfxSolid(0);
        neoDrawPixel(x, 194);
    } else {
        neoGfxColour(9);
        neoGfxSolid(1);
        neoDrawRect(x - 6, 202, x + 6, 204);
        neoGfxColour(12);
        neoDrawRect(x - 4, 200, x + 4, 201);
    }
    scenery_patch_city(x - 8);      /* .bsc: if blit.valid then Blit.Cache.Patch */
}

void render_refresh_cities(void)
{
    uint8_t i;

    for (i = 0; i < CITY_COUNT; ++i) {
        render_draw_city(i);
    }
}

void render_draw_base(uint8_t damaged)
{
    g_baseDamaged = damaged;
    neoGfxColour(0);                                /* black plinth  */
    neoGfxSolid(1);
    neoDrawRect(152, 194, 168, 205);
    neoGfxColour(4);
    neoDrawRect(152, 206, 168, 213);
    if (damaged == 0) {
        neoGfxColour(7);
        neoDrawRect(156, 198, 164, 200);
        neoGfxColour(4);
        neoDrawRect(154, 201, 166, 204);
        neoGfxColour(3);
        neoDrawRect(158, 194, 162, 197);
    } else {
        neoGfxColour(9);
        neoDrawRect(154, 202, 158, 204);
        neoDrawRect(163, 201, 167, 204);
        neoGfxColour(15);
        neoGfxSolid(0);
        neoDrawPixel(160, 198);
    }
    scenery_patch_city(152);        /* .bsc: if blit.valid then Blit.Cache.Patch */
}

/* ------------------------------------------------------------------ */
/* Status and ammo (.bsc Draw.Status/Draw.Ammo.Dots)                    */
/* ------------------------------------------------------------------ */

void render_draw_status(void)
{
    neoGfxColour(0);                                /* clear the top band */
    neoGfxSolid(1);
    neoDrawRect(0, 0, 319, 19);
    neoSetCursor(0, 0);
    printf("SCORE %ld", (long)g_score);
    neoSetCursor(18, 0);
    printf("WAVE %u  X%u", (unsigned)g_wave, (unsigned)g_multiplier);
    neoSetCursor(34, 0);
    printf("HI %ld", (long)g_highscore);
    neoSetCursor(0, 1);
    printf("ABM %u  BASE %u  SPARE %u",
           (unsigned)(g_ammoBase + g_ammoReserve),
           (unsigned)g_ammoBase, (unsigned)g_spareCities);
    g_statusDirty = 0;
}

void render_draw_ammo_dots(void)
{
    uint8_t i;

    neoGfxColour(4);
    neoGfxSolid(1);
    neoDrawRect(144, 212, 176, 216);
    if (g_ammoBase > 0) {
        neoGfxColour(3);
        neoGfxSolid(0);
        for (i = 0; i < g_ammoBase; ++i) {
            neoDrawPixel(146 + i * 3, 214);
        }
    }
    g_ammoDrawn = g_ammoBase;
}

/* ------------------------------------------------------------------ */
/* Aim sprite (.bsc Draw.Aim)                                           */
/* ------------------------------------------------------------------ */

void render_draw_aim(void)
{
    uint8_t img = 0x80;

    if ((neoGetTimer32() / 20) & 1) {
        img = 0x81;
    }
    if (img != g_aim.drawnImg || g_aim.x != g_aim.drawnX ||
        g_aim.y != g_aim.drawnY) {
        neoSpriteSet(0, g_aim.x, g_aim.y, (uint8_t)(img & 0x3F), 0,
                     NEO_ANCHOR_C);
        g_aim.drawnImg = img;
        g_aim.drawnX = g_aim.x;
        g_aim.drawnY = g_aim.y;
    }
}

/* ------------------------------------------------------------------ */
/* Playfield (.bsc Begin.Playfield, lines 832-852)                      */
/* ------------------------------------------------------------------ */

void render_begin_playfield(void)
{
    g_blitValid = 0;
    neoCls();
    neoSetTextColour(7, 0);
    render_draw_background();
    render_refresh_cities();
    render_draw_base(0);
    if (g_blitEnabled) {
        /* .bsc line 840: capture the pristine scenery strip (rows 190-239)
         * from video RAM into the graphics-bank cache at $90:$4000. */
        g_blitErr = neoBlitSimple(NEO_PAGE_VIDEO0, 60800u,
                                  NEO_PAGE_GRAPHICS, 0x4000, 16000);
        while (neoBlitterBusy() != 0) {
            /* DMA completion (BASIC Blit.Wait). */
        }
        if (g_blitErr == 0) {
            g_blitValid = 1;
        }
    }
    neoSpriteSet(0, g_aim.x, g_aim.y, 0, 0, NEO_ANCHOR_C);
    g_aim.drawnX = g_aim.x;
    g_aim.drawnY = g_aim.y;
    g_aim.drawnImg = 0x80;
    g_statusDirty = 1;
    g_ammoDrawn = -1;
    render_draw_status();
    render_draw_ammo_dots();
    g_sim.last = neoGetTimer32();
}

/* ------------------------------------------------------------------ */
/* Per-frame rendering (.bsc Draw.Frame)                                */
/* ------------------------------------------------------------------ */

void render_frame(void)
{
    if (g_statusDirty) {
        render_draw_status();
    }
    if (g_ammoBase != g_ammoDrawn) {
        render_draw_ammo_dots();
    }
    render_draw_aim();
}

/* .bsc Draw.Trail.Segment (lines 1766-1796): clip a trail segment to the
 * playable band below the status strip (y >= 20), including off-screen
 * launches. */
void render_draw_trail_segment(int16_t xa, int16_t ya,
                               int16_t xb, int16_t yb, uint8_t c)
{
    uint8_t ok = 1;
    int16_t dx;
    int16_t dy;
    int16_t t;

    if (ya < 20) {
        if (yb < 20) {
            ok = 0;
        } else {
            dx = (int16_t)(xb - xa);
            dy = (int16_t)(yb - ya);
            t = (int16_t)(20 - ya);
            xa = (int16_t)(xa + dx * t / dy);
            ya = 20;
        }
    }
    if (yb < 20) {
        if (ya < 20) {
            ok = 0;
        } else {
            dx = (int16_t)(xb - xa);
            dy = (int16_t)(yb - ya);
            t = (int16_t)(20 - ya);
            xb = (int16_t)(xa + dx * t / dy);
            yb = 20;
        }
    }
    if (ok) {
        neoGfxColour(c);
        neoGfxSolid(0);
        neoDrawLine(xa, ya, xb, yb);
        if (ya == 20) {
            neoDrawPixel(xa, ya);
        }
    }
}

/* .bsc Draw.Explosion (lines 1610-1645): the pixelated pink blast - a
 * wide short box then a tall narrow box, both ink 14 solid, clipped to
 * the screen. */
void render_draw_explosion(uint8_t n)
{
    int16_t stage = (int16_t)(g_explosions[n].radius / 4);
    int16_t r;
    int16_t h;
    int16_t w;
    int16_t x;
    int16_t y;
    int16_t x1;
    int16_t y1;
    int16_t x2;
    int16_t y2;

    if (stage < 1) {
        stage = 1;
    }
    r = (int16_t)(stage * 4);
    h = (int16_t)(r / 2);
    w = (int16_t)(r * 3 / 4);
    x = g_explosions[n].x;
    y = g_explosions[n].y;

    if (y - r < 20 && y + r >= 0 && x - r <= 319 && x + r >= 0) {
        g_statusDirty = 1;
    }
    x1 = (int16_t)(x - r);
    x2 = (int16_t)(x + r);
    y1 = (int16_t)(y - h);
    y2 = (int16_t)(y + h);
    if (x1 < 0) {
        x1 = 0;
    }
    if (y1 < 0) {
        y1 = 0;
    }
    if (x2 > 319) {
        x2 = 319;
    }
    if (y2 > 239) {
        y2 = 239;
    }
    if (x1 <= x2 && y1 <= y2) {
        neoGfxColour(14);
        neoGfxSolid(1);
        neoDrawRect(x1, y1, x2, y2);
    }
    x1 = (int16_t)(x - w);
    x2 = (int16_t)(x + w);
    y1 = (int16_t)(y - r);
    y2 = (int16_t)(y + r);
    if (x1 < 0) {
        x1 = 0;
    }
    if (y1 < 0) {
        y1 = 0;
    }
    if (x2 > 319) {
        x2 = 319;
    }
    if (y2 > 239) {
        y2 = 239;
    }
    if (x1 <= x2 && y1 <= y2) {
        neoGfxColour(14);
        neoGfxSolid(1);
        neoDrawRect(x1, y1, x2, y2);
    }
    g_explosions[n].drawn = stage;
}

/* .bsc Draw.Enemy.Trail (lines 1798-1817): the full polyline from the
 * spawn point through the bend ring to the current position. */
void render_draw_enemy_trail(uint8_t n)
{
    uint8_t c = 1;
    uint8_t j;

    if (g_enemies[n].alive == 0) {
        return;
    }
    if (g_enemies[n].kind == 1) {
        c = 6;
    }
    if (g_enemies[n].kind == 2) {
        c = 5;
    }
    if (g_enemies[n].vtxN > 0) {
        render_draw_trail_segment(g_enemies[n].sx, g_enemies[n].sy,
                                  g_enemies[n].vtx[0], g_enemies[n].vty[0],
                                  c);
        for (j = 0; j + 1 < g_enemies[n].vtxN; ++j) {
            render_draw_trail_segment(g_enemies[n].vtx[j],
                                      g_enemies[n].vty[j],
                                      g_enemies[n].vtx[j + 1],
                                      g_enemies[n].vty[j + 1], c);
        }
        render_draw_trail_segment(
            g_enemies[n].vtx[g_enemies[n].vtxN - 1],
            g_enemies[n].vty[g_enemies[n].vtxN - 1],
            g_enemies[n].x, g_enemies[n].y, c);
    } else {
        render_draw_trail_segment(g_enemies[n].sx, g_enemies[n].sy,
                                  g_enemies[n].x, g_enemies[n].y, c);
    }
}

/* .bsc Redraw.Dynamic (lines 1828-1850): repaint every live ABM trail,
 * enemy trail and explosion after a clear crossed them; forces the ammo
 * dots to redraw next frame. */
void render_redraw_dynamic(void)
{
    uint8_t i;

    for (i = 0; i < ABM_SLOTS; ++i) {
        if (g_abms[i].alive) {
            neoGfxColour(3);
            neoGfxSolid(0);
            neoDrawLine(160, 196, g_abms[i].x, g_abms[i].y);
            if (g_mousePresent) {
                input_read_mouse();
            }
        }
    }
    for (i = 0; i < MAX_ENEMIES; ++i) {
        if (g_enemies[i].alive) {
            render_draw_enemy_trail(i);
            if (g_mousePresent) {
                input_read_mouse();
            }
        }
    }
    for (i = 0; i < EXP_SLOTS; ++i) {
        if (g_explosions[i].alive) {
            render_draw_explosion(i);
            if (g_mousePresent) {
                input_read_mouse();
            }
        }
    }
    g_ammoDrawn = -1;
}
