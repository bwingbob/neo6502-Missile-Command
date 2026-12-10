#!/usr/bin/env python3
"""Build the sprite sheets for Missile Command (Atari 2600 style).

The sheets use the exact layout expected by makeimg.zip: a 16-pixel palette
strip, then 16x16 or 32x32 work cells with 8-pixel gutters.  Magenta is the
sprite transparency colour; all other pixels use the firmware palette RGB
values so makeimg maps them to the intended colour indexes.
"""

import math
from pathlib import Path
from PIL import Image, ImageDraw

PALETTE = [
    (0, 0, 0), (255, 0, 77), (0, 228, 54), (255, 236, 39),
    (29, 43, 83), (126, 37, 83), (41, 173, 255), (255, 241, 232),
    (0, 0, 0), (95, 87, 79), (0, 135, 81), (255, 163, 0),
    (171, 82, 54), (131, 118, 156), (255, 204, 170), (194, 195, 199),
]
BLACK, RED, GREEN, YELLOW, BLUE, MAGENTA, CYAN, WHITE = PALETTE[:8]
DKGREY, BROWN, LGREY = PALETTE[9], PALETTE[12], PALETTE[15]
ORANGE = PALETTE[11]
TRANSPARENT = (255, 0, 255)


def new_sheet(size, rows):
    count = 8 if size == 32 else 16
    width = 8 + (size + 8) * count
    height = 16 + 8 + (size + 8) * rows
    im = Image.new("RGB", (width, height), (64, 64, 64))
    d = ImageDraw.Draw(im)
    strip = width // 16
    for i, rgb in enumerate(PALETTE):
        x = strip * i + (width - strip * 16) // 2
        d.rectangle([x + 1, 1, x + strip - 1, 14], fill=rgb, outline=(255, 255, 255))
    for row in range(rows):
        for col in range(count):
            x = col * (size + 8) + 8
            y = row * (size + 8) + 24
            d.rectangle([x - 1, y - 1, x + size, y + size],
                        fill=TRANSPARENT, outline=(255, 255, 255), width=1)
    return im, d, count


def draw_16(d, index, pixels):
    """pixels: iterable of (x, y, colour)."""
    count = 16
    x0 = (index % count) * 24 + 8
    y0 = (index // count) * 24 + 24
    for px, py, colour in pixels:
        d.point((x0 + px, y0 + py), fill=colour)


def draw_32(d, index, pixels):
    count = 8
    x0 = (index % count) * 40 + 8
    y0 = (index // count) * 40 + 24
    for px, py, colour in pixels:
        d.point((x0 + px, y0 + py), fill=colour)


def line_pts(x1, y1, x2, y2, colour):
    """Simple Bresenham line for crisp 1-pixel sprite details."""
    pts = []
    dx = abs(x2 - x1)
    dy = -abs(y2 - y1)
    sx = 1 if x1 < x2 else -1
    sy = 1 if y1 < y2 else -1
    err = dx + dy
    while True:
        pts.append((x1, y1, colour))
        if x1 == x2 and y1 == y2:
            break
        e2 = 2 * err
        if e2 >= dy:
            err += dy
            x1 += sx
        if e2 <= dx:
            err += dx
            y1 += sy
    return pts


def rect_pts(x1, y1, x2, y2, colour):
    return [(x, y, colour) for y in range(y1, y2 + 1) for x in range(x1, x2 + 1)]


def ring_pts(cx, cy, r, colour):
    pts = []
    for a in range(0, 360, 4):
        rad = a * 3.14159265 / 180
        pts.append((int(cx + r * math.cos(rad)),
                    int(cy + r * math.sin(rad)), colour))
    return pts


def build_16(path):
    im, d, _ = new_sheet(16, 8)

    # $80 - crosshair target (blink frame 1)
    p = line_pts(1, 8, 14, 8, WHITE) + line_pts(8, 1, 8, 14, WHITE)
    p += line_pts(1, 3, 1, 5, CYAN) + line_pts(14, 11, 14, 13, CYAN)
    p += rect_pts(7, 7, 9, 9, RED)
    draw_16(d, 0, p)

    # $81 - crosshair target (blink frame 2)
    p = rect_pts(6, 6, 9, 9, YELLOW) + [(8, 8, WHITE), (7, 8, RED), (9, 8, RED)]
    draw_16(d, 1, p)

    # $82 - launching base
    p = rect_pts(6, 6, 9, 8, WHITE)
    p += rect_pts(5, 9, 10, 12, BLUE) + rect_pts(3, 13, 12, 15, BLUE)
    p += rect_pts(7, 2, 8, 5, YELLOW)
    draw_16(d, 2, p)

    # $83 - player ABM
    p = rect_pts(7, 2, 8, 5, YELLOW) + rect_pts(7, 6, 8, 13, WHITE)
    draw_16(d, 3, p)

    # $84 - enemy ICBM
    p = rect_pts(7, 2, 8, 4, RED) + rect_pts(6, 5, 9, 10, WHITE)
    p += rect_pts(7, 11, 8, 15, BLUE)
    draw_16(d, 4, p)

    # $85 - dumb cruise missile
    p = rect_pts(6, 2, 9, 5, CYAN) + rect_pts(7, 6, 8, 12, WHITE)
    p += [(5, 13, CYAN), (10, 13, CYAN)]
    draw_16(d, 5, p)

    # $86 - smart cruise missile (evasive)
    p = rect_pts(7, 2, 8, 5, MAGENTA) + rect_pts(6, 6, 9, 11, RED)
    p += [(4, 12, CYAN), (5, 13, CYAN), (11, 12, CYAN), (10, 13, CYAN)]
    draw_16(d, 6, p)

    # $87 - living city
    p = rect_pts(2, 5, 13, 15, BLUE)
    p += rect_pts(4, 7, 5, 8, YELLOW) + rect_pts(8, 7, 9, 8, YELLOW)
    p += rect_pts(11, 7, 12, 8, YELLOW) + rect_pts(6, 11, 7, 12, YELLOW)
    p += rect_pts(10, 11, 11, 12, YELLOW)
    p += rect_pts(7, 2, 8, 4, CYAN)
    draw_16(d, 7, p)

    # $88 - destroyed city crater
    p = [(x, 14 - int(3 * (1 - ((x - 8) / 8) ** 2)), DKGREY) for x in range(1, 16)]
    p += rect_pts(2, 14, 13, 15, BROWN)
    draw_16(d, 8, p)

    # $89 - destroyed missile base
    p = rect_pts(2, 12, 6, 14, DKGREY) + rect_pts(8, 11, 13, 14, DKGREY)
    p += [(5, 9, LGREY), (9, 8, LGREY), (12, 10, LGREY)]
    draw_16(d, 9, p)

    # $8A-$8D - compact 16x16 explosions.  The old 32x32 rings cost four
    # times as much sprite-layer work whenever an explosion changed frame.
    for i, (r, outer, inner) in enumerate(((3, WHITE, YELLOW),
                                           (5, YELLOW, ORANGE),
                                           (7, ORANGE, RED),
                                           (7, DKGREY, BROWN))):
        pts = ring_pts(8, 8, r, outer)
        pts += ring_pts(8, 8, max(1, r - 2), inner)
        pts += rect_pts(7, 7, 8, 8, WHITE)
        draw_16(d, 10 + i, pts)

    # $8E - jet bomber, measured from the arcade capture (f120, flying
    # right): magenta side-on plane - 16 px fuselage, rear tail fin and
    # tailplane, centre canopy, main wing swept down-and-back.  Flipped
    # in flight for right-to-left passes.
    p = rect_pts(4, 2, 5, 3, MAGENTA)           # tail fin top
    p += rect_pts(6, 4, 9, 5, MAGENTA)          # fin
    p += rect_pts(0, 6, 1, 7, MAGENTA)          # tailplane
    p += rect_pts(8, 6, 11, 7, MAGENTA)         # canopy
    p += rect_pts(0, 7, 15, 8, MAGENTA)         # fuselage
    p += rect_pts(8, 9, 11, 10, MAGENTA)        # wing root
    p += rect_pts(6, 11, 9, 12, MAGENTA)        # wing sweep
    p += rect_pts(4, 13, 7, 14, MAGENTA)
    p += rect_pts(2, 15, 3, 15, MAGENTA)
    draw_16(d, 14, p)

    # $8F - flying saucer/satellite, measured from the arcade capture
    # (f1020, drifting left at constant altitude): magenta spoked
    # starburst - solid stepped core with outer diagonal spokes.
    # Symmetric, so no flip in flight.
    p = rect_pts(0, 0, 1, 1, MAGENTA)           # outer spokes
    p += rect_pts(14, 0, 15, 1, MAGENTA)
    p += rect_pts(2, 2, 3, 3, MAGENTA)          # inner spokes
    p += rect_pts(6, 2, 9, 3, MAGENTA)
    p += rect_pts(12, 2, 13, 3, MAGENTA)
    p += rect_pts(4, 4, 11, 5, MAGENTA)         # upper shoulders
    p += rect_pts(2, 6, 13, 9, MAGENTA)         # core
    p += rect_pts(4, 10, 11, 11, MAGENTA)
    p += rect_pts(2, 12, 3, 13, MAGENTA)
    p += rect_pts(6, 12, 9, 13, MAGENTA)
    p += rect_pts(12, 12, 13, 13, MAGENTA)
    p += rect_pts(0, 14, 1, 15, MAGENTA)
    p += rect_pts(14, 14, 15, 15, MAGENTA)
    draw_16(d, 15, p)

    # $90 - smart missile head: the arcade's downward half-diamond in
    # magenta (palette 5, the smart-trail colour), pixel shape measured
    # from the user's arcade capture at ~35 s (10 wide tapering 6, 2).
    p = rect_pts(3, 5, 12, 6, MAGENTA)          # flat top
    p += rect_pts(5, 7, 10, 8, MAGENTA)         # taper
    p += rect_pts(7, 9, 8, 10, MAGENTA)         # point
    draw_16(d, 16, p)

    # $91 - LOW ammo warning: dark plate with white "LOW" glyphs, drawn
    # below the launcher when the last batch (6) is on the pad.  Fixed
    # colours so it reads on every wave scheme.
    p = rect_pts(2, 4, 13, 11, DKGREY)          # plate
    p += rect_pts(4, 6, 4, 10, WHITE)           # L
    p += rect_pts(4, 10, 6, 10, WHITE)
    p += rect_pts(7, 6, 9, 6, WHITE)            # O
    p += rect_pts(7, 10, 9, 10, WHITE)
    p += rect_pts(7, 7, 7, 9, WHITE)
    p += rect_pts(9, 7, 9, 9, WHITE)
    p += rect_pts(11, 6, 11, 10, WHITE)         # W
    p += rect_pts(13, 6, 13, 10, WHITE)
    p += rect_pts(12, 8, 12, 10, WHITE)
    draw_16(d, 17, p)

    im.save(path)


def build_32(path):
    # $C0-$C6 - launcher mound, one 32x32 variant per loaded-ABM count
    # (0-6), drawn at (146, 188) so the dome lands on game rows 196-205.
    # Dome pixels use palette 13, dot pixels palette 8 - both re-pointed
    # to the wave's band / city colours at each wave start.
    # Geometry recovered from the hand-edited art (symmetric about
    # game x 161.5); cell coords here match the draw origin exactly
    # (cell x = game x - 146, cell y = game y - 188).
    dome = PALETTE[13]                          # lavender: palette 13,
    dot = PALETTE[8]                            # black: palette 8
    # Dome silhouette: one row per line, widening by 2 px per row,
    # every row symmetric about x 161.5.
    rows = [(157, 166, 196), (156, 167, 197), (155, 168, 198),
            (154, 169, 199), (153, 170, 200), (152, 171, 201),
            (151, 172, 202), (150, 173, 203), (149, 174, 204),
            (148, 175, 205)]
    # Pyramid dots (2x2) in fill order: game (x, y) top-left.  Bottom
    # row, then middle row, then the peak - all centred on x 161.5.
    dots = [(153, 203), (161, 203), (169, 203),
            (157, 200), (165, 200), (161, 197)]

    im, d, _ = new_sheet(32, 1)
    for n in range(0, 7):
        pts = []
        for gx1, gx2, gy in rows:
            pts += rect_pts(gx1 - 146, gy - 188, gx2 - 146, gy - 188,
                            dome)
        for k in range(0, n):
            gx, gy = dots[k]
            pts += rect_pts(gx - 146, gy - 188, gx - 146 + 1, gy - 188 + 1,
                            dot)
        draw_32(d, n, pts)
    im.save(path)


def main():
    here = Path(__file__).resolve().parent
    build_16(here / "sprite_16.png")
    build_32(here / "sprite_32.png")
    print("Created sprite_16.png and sprite_32.png")


if __name__ == "__main__":
    main()
