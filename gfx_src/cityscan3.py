#!/usr/bin/env python3
"""Full-colour ASCII maps of one city and the battery, plus a destroyed-city
rubble scan across the capture."""
import numpy as np
import imageio

r = imageio.get_reader('atari000.avi')
fr = r.get_data(0)


def census(a, x0, x1, y0, y1):
    cols = {}
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            c = tuple(int(v) for v in a[y, x])
            if sum(c) > 60:
                cols[c] = cols.get(c, 0) + 1
    return sorted(cols.items(), key=lambda kv: -kv[1])


print('city colours (x28..51 y197..208):')
for c, n in census(fr, 28 + 8, 51 + 8, 197, 208):
    print('  ', c, n)
print('battery colours (x140..186 y193..216):')
for c, n in census(fr, 140 + 8, 186 + 8, 193, 216):
    print('  ', c, n)

pal = {}


def sym(c):
    if c not in pal:
        pal[c] = chr(ord('A') + len(pal))
    return pal[c]


print('city map (our x24..55, y196..209; capture +8):')
for y in range(196, 210):
    row = ''
    for x in range(24, 56):
        c = tuple(int(v) for v in fr[y, x + 8])
        row += sym(c) if sum(c) > 60 else '.'
    print('%3d %s' % (y, row))
print('battery map (our x138..182, y192..217):')
for y in range(192, 218):
    row = ''
    for x in range(138, 183):
        c = tuple(int(v) for v in fr[y, x + 8])
        row += sym(c) if sum(c) > 60 else '.'
    print('%3d %s' % (y, row))
print('palette:', pal)

# Rubble scan: green+blue lit-pixel signature per city box across frames.
boxes = [(28, 51), (66, 89), (106, 129), (196, 219), (234, 257), (270, 293)]
prev = None
print('rubble scan (lit px per city box):')
for i in range(0, 3454, 10):
    f = r.get_data(i)
    sig = []
    for (a, b) in boxes:
        s = f[196:212, a + 8:b + 9, :].astype(np.int32)
        sig.append(int((s.sum(axis=2) > 90).sum()))
    sig = tuple(sig)
    if sig != prev:
        print('  f%d %s' % (i, sig))
        prev = sig
