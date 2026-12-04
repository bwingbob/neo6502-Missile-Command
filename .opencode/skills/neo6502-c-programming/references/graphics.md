# Graphics, sprites, mouse, sound, and blitter

## Two display layers

The Neo6502 firmware keeps two separate stores:

- **Console memory** — 53x30 characters at the default mode, with per-cell ink
  and paper colours. `printf`, `putchar`, `neoWriteChar`, and the cursor calls
  operate here.
- **Graphics memory** — 320x240 bytes, one palette index per pixel, plus a
  separate sprite layer in the high nibble when sprites are in use.

Both layers are composited into the same 320x240 graphics memory. Printing a
console character writes its foreground **and** background pixels. The paper
colour controls which palette index is written behind glyphs, not whether
existing graphics pixels are preserved. `PAPER_BLACK_TRANSP` (`0x90`) is masked
to index 0 by the firmware, so it paints black; that looks transparent against
a black-cleared graphics layer but does not preserve content underneath console
cells. Draw graphics after console text (as the starter does), or redraw the
covered area.

`neoCls()` clears the console, clears the graphics framebuffer to the current
paper colour, homes the cursor, and resets the graphics defaults. It does not
remove sprites. `neoSpritesReset()` clears the sprite state and the sprite
portion of graphics memory.

## Graphics settings

The current settings are five bytes. The starter sets them explicitly:

```c
neoGfxDefaults(0, 7, 0, 1, 0);  /* AND, XOR, solid, size, flip */
```

| Parameter | Meaning | Default |
|-----------|---------|---------|
| AND mask | `pixel = (old & AND) ^ XOR` | `0` |
| XOR colour | Drawing colour (not a bit mask) | `7` |
| Solid | Non-zero fills shapes and draws image backgrounds | `0` |
| Size | Scale for text/images and pixel-size for shapes | `1` |
| Flip | Bit 0 horizontal, bit 1 vertical (images) | `0` |

`neoGfxColour(c)` is the usual way to set the XOR colour; it also clears the
AND mask to 0. `neoGfxSolid(1)` fills rectangles/ellipses; `neoGfxSolid(0)`
draws outlines. `neoGfxSize(n)` scales text and images by `n` and makes shape
primitives use `n`x`n` pixels.

The formula means drawing a colour overwrites the low nibble and preserves the
high nibble when sprites are active. With no sprites, `AND = 0` gives a plain
overwrite.

## Coordinates, clipping, and text

All graphics primitives use **pixel** coordinates, with `(0,0)` at the top left
and `(319,239)` at the bottom right. Coordinates are signed 16-bit values and
the firmware clips lines, rectangles, ellipses, pixels, and images.

Graphics text is pixel-positioned, not character-cell-positioned. The firmware
draws a 5x7 glyph in a 6-pixel advance, scaled by the draw size:

```c
neoGfxColour(7);
neoGfxSize(1);
neoDrawText(16, 32, "score");
```

The API listing's wording "screen character cell" for function 5,6 is
misleading; the firmware calls `GFXScaledText` with pixel coordinates and
advances 6 pixels per glyph. This was confirmed in the firmware source. The
starter's `neoDrawText()` passes a length-prefixed string, which is what the
firmware expects.

The 53x30 console cell size and the 6x8 font metrics are separate from the 320x240
graphics grid. Do not convert between them unless you deliberately want a
character-aligned layout.

## Palette

The default palette is the Pico-8 set. Entries 0..7 are black, red, green,
yellow, dark blue, dark purple, blue, and white; entries 8..15 are solid black,
dark grey, dark green, orange, brown, lavender, light peach, and light grey.
Entries 16..255 repeat the base colour selected by the high nibble in the
default palette; setting them explicitly gives finer control.

```c
neoSetPalette(10, 255, 128, 0);   /* index, red, green, blue */
uint8_t r, g, b;
neoGetPalette(10, &r, &g, &b);
neoResetPalette();
```

`neoGfxColour()` and `neoWritePixel()` use palette indexes, not RGB values.
The console ink/paper constants (`INK_*`, `PAPER_*`) are separate from the
graphics palette. `PAPER_BLACK_TRANSP` is a console value, not a palette index.

## Clearing and drawing primitives

```c
neoSetTextColour(INK_LIGHT_GREY, PAPER_BLACK_TRANSP);
neoCls();                          /* console + graphics, defaults reset */

neoGfxDefaults(0, 7, 0, 1, 0);
neoGfxColour(10);
neoGfxSolid(1);
neoDrawRect(8, 100, 120, 180);     /* filled corner-to-corner rectangle */
neoGfxSolid(0);
neoDrawLine(8, 100, 120, 180);
neoDrawEllipse(140, 100, 220, 180);
neoDrawPixel(160, 120);
neoDrawText(8, 188, "graphics text");
```

The starter has been run with the line, rectangle, and text calls. Ellipse,
pixel, palette, and image wrappers compile but are not runtime-tested here.

To read or write a single pixel:

```c
uint8_t c = neoReadPixel(160, 120);
neoWritePixel(160, 120, 10);
uint8_t s = neoReadSpritePixel(160, 120);  /* sprite layer only */
```

`neoReadPixel()` returns the background graphics byte; when sprites are in use
the high nibble is masked off. `neoReadSpritePixel()` returns the sprite layer
(high nibble), or 0 when no sprites are in use or the coordinate is out of
bounds; out-of-bounds sets `DERROR`.

## Images, tiles, and the graphics object bank

Drawing an image uses the graphics object bank, a separate 32 KB firmware
memory (`GFX_MEMORY_SIZE = 0x8000`). It is not the 6502 RAM. Image IDs have a
BASIC-compatible mapping for graphics function 7:

| ID range | Meaning |
|----------|---------|
| `$00-$7F` | 16x16 tiles/bitmaps (type 0) |
| `$80-$BF` | 16x16 sprites (type 1), ID `id & 0x3F` |
| `$C0-$FF` | 32x32 sprites (type 2), ID `id & 0x3F` |

Sprites set through group 6 do **not** use that mapping: their image parameter
is `$00-$3F` for 16x16, and bit 6 (`$40`) selects 32x32, giving `$40-$7F` for
32x32 sprites.

To load `graphics.gfx` (or another bank) into graphics object memory, use file
I/O function 2 with destination `$FFFF`:

```c
/* Conceptual helper: length-prefixed filename in CPU RAM. */
static uint8_t namebuf[256];

static void load_graphics(const char *name)
{
    uint8_t n = 0;
    while (name[n] && n < 255) { namebuf[n + 1] = (uint8_t)name[n]; ++n; }
    namebuf[0] = n;

    NEO_SET16(0, (uint16_t)namebuf);  /* filename pointer */
    NEO_SET16(2, 0xFFFF);             /* $FFFF = graphics object memory */
    NEO_CALL(3, 2);                   /* group 3, function 2: load file */
    /* NEO_ERR is the status */
}
```

This helper is not included in the starter and has not been run here. Put
`graphics.gfx` in the emulator storage directory and check `NEO_ERR` after the
call. Loading into an ordinary CPU address (not `$FFFF`) uses the same call.

The first bytes of `graphics.gfx` are a small header. `GFXFindImage()` bounds
each object type against `gfxObjectMemory[type+1]`, so the effective layout is:

| Offset | Meaning | This project's `graphics.gfx` |
|--------|---------|-------------------------------|
| 0 | format/version flag (observed `1`) | `1` |
| 1 | 16x16 tile count | `0` |
| 2 | 16x16 sprite count | `14` |
| 3 | 32x32 sprite count | `0` |

Data starts at offset `$0100`: tiles at `256 + id*128`, then 16x16 sprites at
`256 + tiles*128 + id*128`, then 32x32 sprites at `256 + (tiles+spr16)*128 +
id*512`. In this bank the crosshair is 16x16 sprite 0 (data at `$0100`), drawn
via graphics function 7 as image `$80` and used by group 6 as sprite image `0`.
An earlier revision of this document shifted the header fields by one; that
was wrong and was corrected after a runtime readback test.

## Sprites

Sprites are independent of the graphics drawing layer and live in the high
nibble of graphics memory while active. There are 128 sprite slots, but not all
are usable at once; the firmware documentation calls this "max supported, not a
good idea".

```c
neoSpriteSet(id, x, y, image, flip, anchor);
neoSpriteHide(id);
neoSpritePos(id, &x, &y);
uint8_t hit = neoSpriteCollision(idA, idB, distance);
neoSpriteReset();                       /* clear all sprites */
```

- `image`: `0..63` for 16x16; add `NEO_SPRITE_32` (`0x40`) for 32x32.
- `flip`: bit 0 horizontal, bit 1 vertical.
- `anchor`: `0` centre (default), `1` bottom-left, `2` bottom,
  `3` bottom-right, `4` left, `5` centre, `6` right, `7` top-left, `8` top,
  `9` top-right. The anchor is applied to the image size.
- `flags`: there is no flags argument. `SPRUpdate()` reads only P0..P7, sizes
  from `image & 0x40`, and never reads a flags byte. The API listing's "bit 0
  of flags selects 32x32" is stale, and writing P8 would poke `$FF0C`, outside
  the command block.
- "No change" values: `$80` for image, flip, or anchor; `$8080` (any value with
  high byte `$80`) for x or y. This lets you move or re-colour a sprite without
  restating every field.

`neoSpriteCollision()` compares squared centre distance and returns true when
it is less than or equal to `distance^2`. Both sprites must be visible.
`neoSpritePos()` returns the **centre** coordinates, even when a non-centre
anchor is used.

## Controller

```c
uint8_t pad = neoController();        /* keyboard + all pads */
uint8_t count = neoControllerCount(); /* physical pads; keyboard excluded */
uint32_t state = neoControllerRead(0);
```

Bits, high to low: `Y X B A Down Up Right Left`:

| Bit | Button |
|-----|--------|
| `0x80` | Y |
| `0x40` | X |
| `0x20` | B |
| `0x10` | A |
| `0x08` | Down |
| `0x04` | Up |
| `0x02` | Right |
| `0x01` | Left |

The default controller combines the keyboard (`WASD` + `OPKL` or arrow keys +
`ZXCV`) with physical gamepads. `neoController()` was verified in the emulator
and returned `$00` with nothing pressed.

`neoKeyStatus(HID code)` is the other input path. It reports whether a physical
USB HID key is held down, not ASCII. Use `NEO_KEY_*` constants (`KEY_A = 0x04`,
`KEY_ENTER = 0x28`, `KEY_ESC = 0x29`, `KEY_RIGHT = 0x4F`, ...). This is the
right call for continuous movement; `neoReadChar()` is a queued ASCII event.

## Mouse

```c
if (neoMousePresent()) {
    uint16_t x, y;
    uint8_t buttons, wheel;
    neoMouseState(&x, &y, &buttons, &wheel);
    neoMouseShow(1);
    /* neoMouseMove(x, y); */
}
```

Mouse coordinates are screen pixels (unsigned 16-bit). Button bit 0 is the
primary button, bit 1 secondary, etc., set while pressed. The wheel byte
changes with scrolling. `neoMouseShow(0)` hides the cursor; `neoMouseMove()`
positions it. The mouse wrappers compile but are not runtime-tested here.

## Sound

```c
neoBeep();                                  /* startup beep */
neoPlaySound(channel, NEO_SFX_LASER_SHORT); /* group 8, function 5 */
uint8_t notes = neoSoundStatus(channel);    /* queued notes */
neoResetSound();                            /* silence all channels */
```

The `NEO_SFX_*` names in `neo6502.h` cover the built-in effects (`POSITIVE`,
`NEGATIVE`, `ERROR`, `CONFIRM`, `REJECT`, `SWEEP`, `COIN`, laser, powerup,
victory, defeat, fanfare, alarms, rings, danger, explosions). Channel numbers
are firmware channels; use `neoSoundStatus()` to wait for a channel to drain.
The sound wrappers compile but are not runtime-tested here.

## Blitter

The blitter copies between 6502 RAM, video RAM, and graphics RAM, and can
convert pixel formats. It is asynchronous.

Page bytes:

| Page | Memory |
|------|--------|
| `$00` | 6502 RAM |
| `$80`, `$81` | video RAM |
| `$90` | graphics RAM |

Actions: `0` copy, `1` copy masked (skip the transparent value), `2` solid
masked (paint the solid value where the source is not transparent).

### Simple copy

```c
uint8_t err = neoBlitSimple(NEO_PAGE_CPU, (uint16_t)src,
                            NEO_PAGE_GRAPHICS, (uint16_t)dst, count);
while (neoBlitterBusy()) { /* wait */ }
```

Parameters: P0 from page, P1/P2 from address, P3 to page, P4/P5 to address,
P6/P7 count. The count is a 16-bit byte count, not a pixel count.

### Complex copy

Source and target are descriptors in 6502 RAM, not raw data. A descriptor is 12
bytes:

| Offset | Meaning |
|--------|---------|
| 0-2 | 24-bit address: low, high, page |
| 3 | pad, must be 0 |
| 4-5 | stride in bytes (signed 16-bit) |
| 6 | format: `0` bytes, `1` nibble pairs, `2` bits, `3` high nibble, `4` low nibble |
| 7 | transparent value (source only) |
| 8 | solid value (source only) |
| 9 | height in lines (source only) |
| 10-11 | width in values (source only) |

The source descriptor drives the copy height and width; the target descriptor
supplies its address, stride, and format. Format `1` and `2` are source-only;
`3` and `4` are target-only.

```c
uint8_t err = neoBlitComplex(NEO_BLIT_COPY, (uint16_t)&src_desc,
                             (uint16_t)&dst_desc);
while (neoBlitterBusy()) { }
```

### Blit image

```c
uint8_t err = neoBlitImage(NEO_BLIT_COPY, (uint16_t)src, x, y, 0);
while (neoBlitterBusy()) { }
```

Parameters: P0 action, P1/P2 source, P3/P4 x (signed), P5/P6 y (signed),
P7 destination format (`0` whole byte, `3` high nibble, `4` low nibble).
Clipping is byte-oriented, so a 1-bit image blitted at a negative x loses whole
source bytes rather than individual pixels.

**Important:** `neoBlitSimple()`, `neoBlitComplex()`, and `neoBlitImage()` only
wait for command acceptance (`neoWait()`), not for DMA completion. Always poll
`neoBlitterBusy()` before reading the destination or issuing another blit. The
blitter wrappers compile but have not been run in this project.

## Frame loop

A typical game loop uses the v-blank counter rather than a busy delay:

```c
uint32_t last = neoFrameCount();
while (!done) {
    uint8_t pad = neoController();
    uint32_t now = neoFrameCount();
    if (now != last) {
        last = now;
        update(pad);
        draw();
    }
    /* Poll neoReadChar()/neoKeyStatus() for quit keys. */
}
```

`neoFrameCount()` increments at the start of each v-blank (about 60 Hz on PAL,
50 Hz on NTSC; the emulator follows its configured timing). The 100 Hz system
timer is better for exact delays. Avoid a tight loop that redraws many times
per frame; the API calls are synchronous to the RP2040 and cost time.
