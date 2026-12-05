#!/usr/bin/env python3
"""Track compact sky blobs that move steadily sideways: the arcade jet and
saucer.  Scans every 4th frame, groups blobs into tracks, prints tracks
long enough to be flyers, and dumps enlarged crops of a few frames per
track for visual inspection."""
import json
import numpy as np
import imageio
from PIL import Image

r = imageio.get_reader('gfx_src/atari000.avi')


def blobs(bright):
    lab = np.zeros(bright.shape, np.int32)
    out = []
    cur = 0
    H, W = bright.shape
    for y in range(H):
        for x in np.nonzero(bright[y] & (lab[y] == 0))[0]:
            if lab[y, x]:
                continue
            cur += 1
            stack = [(y, int(x))]
            lab[y, x] = cur
            pts = []
            while stack:
                py, px = stack.pop()
                pts.append((py, px))
                for dy in (-1, 0, 1):
                    for dx in (-1, 0, 1):
                        ny, nx = py + dy, px + dx
                        if (0 <= ny < H and 0 <= nx < W
                                and bright[ny, nx] and not lab[ny, nx]):
                            lab[ny, nx] = cur
                            stack.append((ny, int(nx)))
            ys = [p[0] for p in pts]
            xs2 = [p[1] for p in pts]
            w = max(xs2) - min(xs2) + 1
            h = max(ys) - min(ys) + 1
            if 10 <= w <= 34 and 3 <= h <= 15 and len(pts) >= 14:
                out.append(dict(f=0, x=min(xs2), y=min(ys) + 30,
                                w=w, h=h, area=len(pts)))
    return out


allb = []
for i, fr in enumerate(r):
    if i % 4:
        continue
    sky = fr[30:170, :, :].astype(np.int32)
    bright = sky.sum(axis=2) > 150
    for b in blobs(bright):
        b['f'] = i
        allb.append(b)

print('compact sky blobs:', len(allb))

# Group into tracks: blob near the previous blob (dx within +/-6 px per
# 4-frame step, same y band within 3 px).
tracks = []
for b in allb:
    placed = False
    for t in tracks:
        last = t[-1]
        if (0 < b['f'] - last['f'] <= 12
                and abs(b['y'] - last['y']) <= 4
                and abs(b['x'] - last['x']) <= 10):
            t.append(b)
            placed = True
            break
    if not placed:
        tracks.append([b])

long_tracks = [t for t in tracks if len(t) >= 5]
print('tracks >=5 blobs:', len(long_tracks))
for t in long_tracks:
    dx = t[-1]['x'] - t[0]['x']
    print('f%d..%d x %d->%d (dx %d) y~%d w%d h%d area%d'
          % (t[0]['f'], t[-1]['f'], t[0]['x'], t[-1]['x'], dx,
             t[0]['y'], t[0]['w'], t[0]['h'], t[0]['area']))

json.dump([[dict(f=int(b['f']), x=int(b['x']), y=int(b['y']),
                 w=int(b['w']), h=int(b['h']), area=int(b['area']))
            for b in t] for t in long_tracks],
          open('gfx_src/tracks.json', 'w'))

# Dump enlarged crops of the first blob of each long track.
for k, t in enumerate(long_tracks[:12]):
    b = t[0]
    i = b['f']
    r2 = imageio.get_reader('gfx_src/atari000.avi')
    for j, fr in enumerate(r2):
        if j == i:
            x0 = max(0, b['x'] - 8)
            y0 = max(0, b['y'] - 8)
            crop = fr[y0:y0 + b['h'] + 16, x0:x0 + b['w'] + 16]
            im = Image.fromarray(crop).resize(
                (crop.shape[1] * 8, crop.shape[0] * 8), Image.NEAREST)
            im.save('gfx_src/track%02d_f%d.png' % (k, i))
            break
print('crops written')
