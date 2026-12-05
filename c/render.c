/*
 * render.c - bitmap rendering for the Missile Command C port.
 *
 * Bitmap statement mapping (the .bsc-era statement shapes, plus the
 * arcade-traced explosion octagon):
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
/*                                                                      */
/* Art provenance: measured from the arcade capture gfx_src/atari000.avi */
/* (frame 0, the wave-1 ground scene).  Mapping: our_x = capture_x - 8, */
/* our_y = capture_y - 4 (the capture band rows 210-215 land on our     */
/* 206-211, with GROUND_Y kept at 206 as the gameplay anchor).  The     */
/* arcade ground is a 6-row blue band (13,58,115 -> palette 4) with     */
/* green (104,123,6 -> palette 10) city skylines and one blue dome      */
/* battery; there are no hills and nothing below the band.  The .bsc's  */
/* navy ground fill, orange line and grey ridge hills are gone.         */
/* ------------------------------------------------------------------ */

void render_draw_background(void)
{
    neoGfxColour(4);                                /* the ground band */
    neoGfxSolid(1);
    neoDrawRect(0, GROUND_Y, 319, GROUND_Y + 5);
    /* rows 212..239 stay black (neoCls); the arcade shows nothing
     * below the band but the ammo counter. */
}

/* .bsc Ridge.Segment -> ground band segment: the hills are gone; this
 * repaints the band rows over a clipped x range for the scenery
 * restore path (the function keeps its name and caller). */
void render_draw_ridge(int16_t x1, int16_t x2)
{
    int16_t lo = x1;
    int16_t hi = x2;

    if (lo < 0) {
        lo = 0;
    }
    if (hi > 319) {
        hi = 319;
    }
    if (lo <= hi) {
        neoGfxColour(4);
        neoGfxSolid(1);
        neoDrawRect(lo, GROUND_Y, hi, GROUND_Y + 5);
    }
}

/* ------------------------------------------------------------------ */
/* Cities and base (.bsc Draw.City/Refresh.Cities/Draw.Base)            */
/*                                                                      */
/* Bitmaps measured from the capture (frame 0; mapping above).  A city  */
/* is 24 px wide (our x = city centre -12 .. +11), rows 198..207; its   */
/* bottom two rows sit on the band's top rows.  A destroyed city leaves */
/* a 2x2 green rubble block at the city's left edge and an 8-wide notch */
/* in the band (capture frame 900).  The battery is a stepped blue dome */
/* (30 px wide, rows 196..205) with a green centre tip and green        */
/* launcher tubes on the band rows; capture centre 171 -> drawn on our  */
/* base centre 160.                                                     */
/* ------------------------------------------------------------------ */

#define CITY_GREEN 10
#define BAND_BLUE  4

static void draw_city_alive(int16_t lft)
{
    neoGfxColour(CITY_GREEN);
    neoGfxSolid(1);
    neoDrawRect(lft + 4, 198, lft + 5, 203);    /* tall tower        */
    neoDrawRect(lft + 8, 200, lft + 9, 203);    /* second tower      */
    neoDrawRect(lft + 12, 200, lft + 13, 203);  /* third tower       */
    neoDrawRect(lft + 12, 202, lft + 15, 203);  /*   widened         */
    neoDrawRect(lft + 2, 202, lft + 3, 203);    /* tall tower base   */
    neoDrawRect(lft + 18, 202, lft + 19, 203);  /* fourth tower      */
    neoDrawRect(lft, 204, lft + 21, 205);       /* roof mass         */
    neoDrawRect(lft, 206, lft + 23, 207);       /* band-level base   */
}

static void draw_city_dead(int16_t lft)
{
    neoGfxColour(0);                            /* clear the skyline */
    neoGfxSolid(1);
    neoDrawRect(lft, 198, lft + 23, 205);
    neoGfxColour(BAND_BLUE);
    neoDrawRect(lft, 206, lft + 23, 207);       /* band top restored */
    neoGfxColour(CITY_GREEN);
    neoDrawRect(lft, 204, lft + 1, 205);        /* rubble block      */
    neoGfxColour(0);
    neoDrawRect(lft + 8, 208, lft + 15, 209);   /* crater notch      */
}

void render_draw_city(uint8_t i)
{
    int16_t lft = (int16_t)(g_cityX[i] - 12);

    if (g_cityAlive[i]) {
        draw_city_alive(lft);
    } else {
        draw_city_dead(lft);
    }
    scenery_patch_city(lft);        /* .bsc: if blit.valid then Blit.Cache.Patch */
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
    if (damaged == 0) {
        neoGfxColour(BAND_BLUE);                    /* the dome      */
        neoGfxSolid(1);
        neoDrawRect(154, 196, 159, 197);
        neoDrawRect(162, 196, 167, 197);
        neoDrawRect(152, 198, 159, 199);
        neoDrawRect(162, 198, 169, 199);
        neoDrawRect(150, 200, 153, 201);
        neoDrawRect(156, 200, 157, 201);
        neoDrawRect(160, 200, 161, 201);
        neoDrawRect(164, 200, 167, 201);
        neoDrawRect(148, 202, 153, 203);
        neoDrawRect(156, 202, 165, 203);
        neoDrawRect(168, 202, 175, 203);
        neoDrawRect(146, 204, 147, 205);
        neoDrawRect(150, 204, 153, 205);
        neoDrawRect(156, 204, 159, 205);
        neoDrawRect(162, 204, 165, 205);
        neoDrawRect(168, 204, 171, 205);
        neoDrawRect(174, 204, 175, 205);
        neoGfxColour(CITY_GREEN);                   /* tip + tubes   */
        neoDrawRect(160, 194, 161, 199);
        neoDrawRect(154, 200, 155, 201);
        neoDrawRect(158, 200, 159, 201);
        neoDrawRect(162, 200, 163, 201);
        neoDrawRect(154, 202, 155, 203);
        neoDrawRect(166, 202, 167, 203);
        neoDrawRect(148, 204, 149, 205);
        neoDrawRect(154, 204, 155, 205);
        neoDrawRect(160, 204, 161, 205);
        neoDrawRect(166, 204, 167, 205);
        neoDrawRect(172, 204, 173, 205);
        neoDrawRect(150, 206, 151, 207);            /* band top tubes */
        neoDrawRect(155, 206, 156, 207);
        neoDrawRect(159, 206, 160, 207);
        neoDrawRect(163, 206, 164, 207);
        neoDrawRect(167, 206, 168, 207);
        neoDrawRect(171, 206, 172, 207);
        neoDrawRect(175, 206, 176, 207);
        neoDrawRect(150, 208, 151, 209);
        neoDrawRect(161, 208, 162, 209);
        neoDrawRect(172, 208, 173, 209);
        neoDrawRect(148, 210, 149, 211);
        neoDrawRect(152, 210, 153, 211);
        neoDrawRect(160, 210, 161, 211);
        neoDrawRect(164, 210, 165, 211);
        neoDrawRect(172, 210, 173, 211);
        neoDrawRect(176, 210, 177, 211);
    } else {
        /* Damaged battery: a low rubble mound.  The capture never shows
         * a destroyed launcher, so this is an interpretation in the
         * same colours: dome area cleared, mound on the band top. */
        neoGfxColour(0);
        neoGfxSolid(1);
        neoDrawRect(144, 194, 177, 205);
        neoGfxColour(BAND_BLUE);
        neoDrawRect(144, 206, 177, 211);            /* band, tubes gone */
        neoDrawRect(148, 204, 173, 205);            /* the mound    */
        neoGfxColour(CITY_GREEN);
        neoDrawRect(159, 202, 160, 203);
    }
    scenery_patch_city(144);        /* .bsc: if blit.valid then Blit.Cache.Patch */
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

    neoGfxColour(0);                /* black below the band           */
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
    scenery_capture();              /* .bsc lines 839-842 */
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

/* Explosion rendering - the arcade's octagonal ring, ported from
 * DrawExplosion/DrawOctagon ($5e71-$5ec6).  Each explosion draws a
 * one-pixel ring outline at its current radius; on each update the
 * outline steps from the previous radius to the new one (expanding
 * rings painted, shrinking rings erased, exactly as the arcade does
 * with its cycling colour $80+%PPx00000 vs colour 0).  The octagon is
 * the arcade's shallow-slope shape (delta steps with xdelta = radius -
 * ydelta*3/8), not a perfect octagon.
 *
 * Radii are playfield-scaled from the arcade table (see entities.c):
 * native radius R covers 2*R+1 native px, ~1.2x on our screen. */

extern void render_explosion_band(int16_t x, int16_t y, int16_t a,
                                  int16_t b);

/* One horizontal span of the arcade's octagon outline at the given
 * radius row.  Matches DrawOctagon ($5e9f-$5ec6): starting from
 * (radius, 0), each iteration draws the 4 points at (±xdelta, ±ydelta)
 * plus the 4 transposed points, then advances ydelta by 1 and derives
 * xdelta = radius - ydelta*3/8 (the arcade's shallow-slope octagon;
 * the deltas meet around 8*radius/11). */
static void expl_pix(int16_t x, int16_t y)
{
    if (x >= 0 && x <= 319 && y >= 0 && y <= 239) {
        neoDrawPixel(x, y);         /* the arcade clips per pixel */
    }
}

static void expl_octagon(int16_t x, int16_t y, int16_t radius)
{
    int16_t dx = radius;
    int16_t dy = 0;

    for (;;) {
        /* DrawFourPix(X,Y) and the transposed DrawFourPix(Y,X):
         * 8 mirrored points per iteration. */
        expl_pix((int16_t)(x + dx), (int16_t)(y + dy));
        expl_pix((int16_t)(x - dx), (int16_t)(y + dy));
        expl_pix((int16_t)(x + dx), (int16_t)(y - dy));
        expl_pix((int16_t)(x - dx), (int16_t)(y - dy));
        expl_pix((int16_t)(x + dy), (int16_t)(y + dx));
        expl_pix((int16_t)(x - dy), (int16_t)(y + dx));
        expl_pix((int16_t)(x + dy), (int16_t)(y - dx));
        expl_pix((int16_t)(x - dy), (int16_t)(y - dx));
        /* step ($5eb5-$5ec6): ydelta += 1; xdelta = radius - ydelta*3/8 */
        dy = (int16_t)(dy + 1);
        dx = (int16_t)(radius - dy * 3 / 8);
        if (dx < dy) {
            break;              /* the deltas have met */
        }
    }
}

/* Draw the ring band from radius a to radius b: paint when expanding
 * (b > a), erase when shrinking.  Mirrors DrawExplosion's two loops.
 * Concentric outlines fill the octagon solid (as in the arcade, where
 * every intermediate ring stays painted); the colour is the .bsc-era
 * blast ink 14 - the arcade cycles its blast colour between two
 * palette indices per frame, which the firmware palette here cannot
 * reproduce statically (documented deviation).  Shared with
 * entities.c's shrink path. */
void render_explosion_band(int16_t x, int16_t y, int16_t a, int16_t b)
{
    if (a == b) {
        return;
    }
    if (b > a) {
        neoGfxColour(14);
        neoGfxSolid(0);
        while (a < b) {
            a += 1;
            expl_octagon(x, y, a);
        }
    } else {
        neoGfxColour(0);
        neoGfxSolid(0);
        while (a > b) {
            expl_octagon(x, y, a);
            a -= 1;
        }
    }
}

/* .bsc Draw.Explosion shape retired: the arcade draws an octagonal
 * ring outline (expanding painted, shrinking erased), not the .bsc's
 * solid pink boxes. */
void render_draw_explosion(uint8_t n)
{
    int16_t x = g_explosions[n].x;
    int16_t y = g_explosions[n].y;
    int16_t before = (int16_t)g_expRadiiPx[g_explosions[n].age];
    int16_t after = (int16_t)g_expRadiiPx[g_explosions[n].age + 1];

    if (y - after < 20 && y + after >= 0 && x - after <= 319 &&
        x + after >= 0) {
        g_statusDirty = 1;
    }
    render_explosion_band(x, y, before, after);
    g_explosions[n].drawn = (int16_t)after;
}

/* .bsc Draw.Enemy.Trail (lines 1798-1817): the full polyline from the
 * spawn point through the bend ring to the current position.  Smart
 * bombs (kind 2) are excluded: the arcade shows only the half-diamond
 * marker, so neither the incremental segment nor this repaint path may
 * draw a trail for them. */
void render_draw_enemy_trail(uint8_t n)
{
    uint8_t c = 1;
    uint8_t j;

    if (g_enemies[n].alive == 0) {
        return;
    }
    if (g_enemies[n].kind == 2) {
        return;                     /* smart bombs fly clean */
    }
    if (g_enemies[n].kind == 1) {
        c = 6;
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
