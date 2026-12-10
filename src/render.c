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

void render_apply_wave_colors(void)
{
    /* Arcade-style scheme rotation: the arcade disassembly
     * (6502disassembly.com wave guide, colour table) changes the
     * screen scheme every 2 waves over 10 sets, then repeats.  Pair 0
     * (waves 1/2) keeps the measured capture art (gfx_src/atari000.avi
     * frame 0); the later pairs translate the arcade table to the
     * Neo6502 default palette (no cyan/magenta entries: blue/dark
     * purple stand in).  Indices:
     *   0=black 1=red 2=green 3=yellow 4=dark blue 5=dark purple
     *   6=blue 7=white 10=dark green 15=light grey. */
    static const uint8_t bandTab[10] = { 4, 3, 6, 1, 3, 3, 2, 2, 1, 3 };
    static const uint8_t cityTab[10] = { 10, 6, 3, 3, 5, 0, 0, 7, 3, 2 };
    static const uint8_t bgTab[10]   = { 0, 0, 0, 0, 4, 6, 5, 3, 7, 1 };
    /* Incoming (ICBM) and ABM trail colours: the arcade's ICBM and ABM
     * columns - the trail colour rotates with the scheme (wave 19/20
     * incoming is black on the red sky).  One deviation: pair 4's ABM
     * column is black in the arcade, whose sky there is a lighter blue
     * than our dark blue - black would vanish, so blue stands in. */
    static const uint8_t trailTab[10] = { 1, 2, 1, 3, 1, 1, 0, 0, 5, 0 };
    static const uint8_t abmTab[10]   = { 6, 6, 2, 6, 6, 6, 3, 1, 2, 6 };
    uint8_t idx = (uint8_t)(((g_wave - 1) / 2) % 10);

    g_colorBand = bandTab[idx];
    g_colorCity = cityTab[idx];
    g_colorBg   = bgTab[idx];
    g_colorTrail = trailTab[idx];
    g_colorAbm = abmTab[idx];

    /* The launcher mound's image pixels use palette indices 13 (dome)
     * and 8 (dots) - free entries nothing else draws with.  The image
     * path writes the framebuffer low nibble, whose colour is looked
     * up at display time, so re-pointing these two entries recolours
     * the mound with the wave's band / city colours. */
    {
        uint8_t r;
        uint8_t g;
        uint8_t b;

        neoGetPalette(g_colorBand, &r, &g, &b);
        neoSetPalette(13, r, g, b);
        neoGetPalette(g_colorCity, &r, &g, &b);
        neoSetPalette(8, r, g, b);
    }
}

/* Readable console ink for the current background: black on light
 * schemes, white otherwise. */
uint8_t render_text_colour(void)
{
    return (g_colorBg == 3 || g_colorBg == 7 || g_colorBg == 14 ||
            g_colorBg == 15) ? 0 : 7;
}

void render_draw_background(void)
{
    /* Sky/background fill (full screen) then ground band. */
    neoGfxColour(g_colorBg);
    neoGfxSolid(1);
    neoDrawRect(0, 0, 319, 239);
    neoGfxColour(g_colorBand);
    neoDrawRect(0, GROUND_Y, 319, GROUND_Y + 5);
    /* rows 212..239 keep bg (ammo counter is drawn over it). */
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
        neoGfxColour(g_colorBand);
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

#define CITY_GREEN g_colorCity
#define BAND_BLUE  g_colorBand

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
    neoGfxColour(g_colorBg);                    /* clear the skyline */
    neoGfxSolid(1);
    neoDrawRect(lft, 198, lft + 23, 205);
    neoGfxColour(BAND_BLUE);
    neoDrawRect(lft, 206, lft + 23, 207);       /* band top restored */
    neoGfxColour(CITY_GREEN);
    neoDrawRect(lft, 204, lft + 1, 205);        /* rubble block      */
    neoGfxColour(g_colorBg);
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
        /* The launcher mound: a 32x32 bank image ($C0 + the loaded
         * count), one variant per dot count with the ammo pyramid
         * baked in.  Dome pixels ride palette 13 and dot pixels
         * palette 8, re-pointed to the wave's band / city colours at
         * each wave start.  Drawn through the image path (verified
         * working); scenery_patch_city below keeps the blit cache in
         * sync so scenery restores repaint the mound. */
        neoGfxSolid(0);
        neoDrawImage(146, 188, (uint8_t)(0xC0 + g_ammoBase));
    } else {
        /* Damaged battery: a low rubble mound.  The capture never shows
         * a destroyed launcher, so this is an interpretation in the
         * same colours: dome area cleared, mound on the band top. */
        neoGfxColour(g_colorBg);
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

/* The mound is draw-layer pixels now (it used to ride the sprite
 * plane, above every trail), so a trail segment crossing it paints
 * over the dome art - and trails persist, so the pixels would sit
 * there until the next mound redraw.  Call this after any draw whose
 * bounding box may have touched the mound image (146..177 x 188..219);
 * it repaints the art over the intruding pixels.  Cheap: four
 * compares, and the 32x32 image draw only when actually crossed. */
void render_mound_repaint(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    if (g_baseDamaged != 0) {
        return;                     /* rubble art has no dome to guard */
    }
    if (x1 > 177 || x2 < 146 || y1 > 219 || y2 < 188) {
        return;
    }
    neoGfxSolid(0);
    neoDrawImage(146, 188, (uint8_t)(0xC0 + g_ammoBase));
    scenery_patch_city(144);
}

/* ------------------------------------------------------------------ */
/* Status and ammo (.bsc Draw.Status/Draw.Ammo.Dots)                    */
/* ------------------------------------------------------------------ */

void render_draw_status(void)
{
    neoGfxColour(g_colorBg);                        /* clear the top band */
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

/* "LOW" as 3x5 pixel glyphs (DrawPixel - the only draw call verified
 * to reach the strip below the band), centred under the launcher at
 * x 153-165, rows 213-217. */
static const uint8_t lowGlyphs[3][16] = {
    { 0, 0, 0, 1, 0, 2, 0, 3, 0, 4, 1, 4, 2, 4, 255, 255 },      /* L */
    { 1, 0, 0, 1, 2, 1, 0, 2, 2, 2, 0, 3, 2, 3, 1, 4 },          /* O */
    { 0, 0, 0, 1, 0, 2, 1, 2, 3, 0, 3, 1, 3, 2, 3, 3 }           /* W */
};
static const uint8_t lowGlyphX[3] = { 153, 157, 162 };

static void draw_low_text(uint8_t colour)
{
    uint8_t g;
    uint8_t i;

    neoGfxColour(colour);
    for (g = 0; g < 3; ++g) {
        for (i = 0; i < 16; i += 2) {
            if (lowGlyphs[g][i] != 255) {
                neoDrawPixel((int16_t)(lowGlyphX[g] + lowGlyphs[g][i]),
                             (int16_t)(213 + lowGlyphs[g][i + 1]));
            }
        }
    }
}

void render_draw_ammo_dots(void)
{
    /* The launcher mound: redraw the image for the current loaded
     * count (the pyramid is baked into the art), then re-sync the
     * blit cache so scenery restores repaint the mound. */
    render_draw_base(0);
    /* The LOW warning: pixel glyphs below the launcher - erase the old
     * one first, then draw it when the last batch (6) is all that
     * remains. */
    draw_low_text(g_colorBg);
    if ((uint8_t)(g_ammoBase + g_ammoReserve) <= AMMO_BASE) {
        draw_low_text(render_text_colour());
    }
    g_ammoDrawn = g_ammoBase;
}

/* ------------------------------------------------------------------ */
/* Aim sprite (.bsc Draw.Aim)                                           */
/* ------------------------------------------------------------------ */

void render_draw_aim(void)
{
    uint8_t img = 0x80;

    if ((g_ammoBase + g_ammoReserve) <= AMMO_BASE) {
        /* Atari 8-bit: on the last batch the cursor's empty centre
         * turns solid as the low-ammo warning (and stops blinking). */
        img = 0x81;
    } else if ((neoGetTimer32() / 20) & 1) {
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
    uint8_t text = render_text_colour();

    g_blitValid = 0;
    neoSetTextColour(text, g_colorBg);
    neoCls();
    neoSetTextColour(text, g_colorBg);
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

/* Blast rendering - the arcade's filled octagon, ported from
 * DrawExplosion/DrawOctagon ($5e71-$5ec6).  The ROM paints every
 * integer-radius ring outline in the expansion band and erases them on
 * the shrink; the union of the outlines is a FILLED octagon whose row
 * half-widths come from the 3/8 staircase (ydelta += 1; xdelta =
 * radius - ydelta*3/8, mirrored to 8 quadrants).  The port reproduces
 * the same union with grouped horizontal rects (~11 API calls per
 * update) - the ROM writes pixels into its framebuffer directly, but
 * the Neo6502 costs an API transaction per draw call, and the
 * per-pixel ring port measured 57.68 cs/cycle at the maintained load
 * (the user's frame-rate report).  Radii are playfield-scaled x1.2
 * (see entities.c). */

#define BLAST_HW_ROWS 17      /* half-width rows 0..16 (radius max) */

static int16_t blast_hw[17][BLAST_HW_ROWS];
static int16_t blast_m[17];
static uint8_t blast_hw_ready = 0;

static void blast_init_hw(void)
{
    uint8_t r;
    int16_t dx;
    int16_t dy;
    int16_t row;

    for (r = 0; r <= 16; ++r) {
        for (row = 0; row < BLAST_HW_ROWS; ++row) {
            blast_hw[r][row] = 0;
        }
        blast_m[r] = 0;
        dx = (int16_t)r;
        dy = 0;
        for (;;) {
            if (dy < BLAST_HW_ROWS && dx > blast_hw[r][dy]) {
                blast_hw[r][dy] = dx;
            }
            if (dx < BLAST_HW_ROWS && dy > blast_hw[r][dx]) {
                blast_hw[r][dx] = dy;
            }
            if (dy > blast_m[r]) {
                blast_m[r] = dy;
            }
            dy = (int16_t)(dy + 1);
            dx = (int16_t)((int16_t)r - dy * 3 / 8);
            if (dx < dy || dy > (int16_t)r) {
                break;
            }
        }
    }
    blast_hw_ready = 1;
}

/* Fill the blast disc from the centre to the given radius with the
 * colour (colour 0 erases).  Emits one solid rect per group of rows
 * sharing a half-width; the rect set is idempotent over the already
 * painted interior, so expansion just repaints the disc. */
void render_blast_fill(int16_t x, int16_t y, int16_t radius, uint8_t colour)
{
    const int16_t *hw;
    int16_t m;
    int16_t row;

    if (radius <= 0) {
        return;
    }
    if ((uint16_t)radius > 16) {
        radius = 16;
    }
    if (!blast_hw_ready) {
        blast_init_hw();
    }
    hw = blast_hw[radius];
    m = blast_m[radius];

    neoGfxColour(colour);
    neoGfxSolid(1);
    row = 0;
    while (row <= m) {
        /* central band: rows -grp..+grp share the half-width, one
         * rect spans the mirror */
        int16_t hwv = hw[row];
        int16_t row2 = row;

        while (row2 + 1 <= m && hw[row2 + 1] == hwv) {
            row2 += 1;
        }
        if (hwv > 0) {
            neoDrawRect((int16_t)(x - hwv), (int16_t)(y - row2),
                        (int16_t)(x + hwv), (int16_t)(y + row2));
        }
        row = row2 + 1;
    }
    /* corner rows (m < row <= radius): mirrored pairs above/below */
    while (row <= radius) {
        int16_t hwv = hw[row];
        int16_t row2 = row;

        while (row2 + 1 <= radius && hw[row2 + 1] == hwv) {
            row2 += 1;
        }
        if (hwv > 0) {
            neoDrawRect((int16_t)(x - hwv), (int16_t)(y - row2),
                        (int16_t)(x + hwv), (int16_t)(y - row));
            neoDrawRect((int16_t)(x - hwv), (int16_t)(y + row),
                        (int16_t)(x + hwv), (int16_t)(y + row2));
        }
        row = row2 + 1;
    }
}

/* .bsc Draw.Enemy.Trail (lines 1798-1817): the full polyline from the
 * spawn point through the bend ring to the current position.  Smart
 * bombs (kind 2) are excluded: the arcade shows only the half-diamond
 * marker, so neither the incremental segment nor this repaint path may
 * draw a trail for them. */
void render_draw_enemy_trail(uint8_t n)
{
    uint8_t c = g_colorTrail;
    uint8_t j;

    if (g_enemies[n].alive == 0) {
        return;
    }
    if (g_enemies[n].kind == 2) {
        return;                     /* smart bombs fly clean */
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
            neoGfxColour(g_colorAbm);
            neoGfxSolid(0);
            neoDrawLine(160, 196, g_abms[i].x, g_abms[i].y);
        }
    }
    for (i = 0; i < MAX_ENEMIES; ++i) {
        if (g_enemies[i].alive) {
            render_draw_enemy_trail(i);
        }
    }
    for (i = 0; i < EXP_SLOTS; ++i) {
        if (g_explosions[i].alive) {
            /* .radius is the painted state (create seeds it to the
             * sequence's first real radius; the update keeps them in
             * step), so the repaint matches what is on screen. */
            render_blast_fill(g_explosions[i].x, g_explosions[i].y,
                              g_explosions[i].radius, 14);
        }
    }
    /* The ABM trails redraw from (160, 196) - inside the dome - so the
     * mound art must go back on top. */
    render_mound_repaint(0, 0, 319, 239);
    g_ammoDrawn = -1;
}
