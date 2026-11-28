# NeoBasic graphics, sprites, and sound

## Display and palette

- Screen is 320x240 pixels, 256-colour palette indexes 0-255. Sprite/tile
  graphics use 15 palette colours plus transparency.
- Standard indexes: 0 black/transparent, 1 red, 2 green, 3 yellow, 4 blue,
  5 magenta, 6 cyan, 7 white, 8 black, 9 dark grey, 10 dark green, 11 orange,
  12 dark orange, 13 brown, 14 pink, 15 light grey.
- `palette c,r,g,b` sets colour c from 0-255 components (hardware approximates
  to 3:2:3 bits); `palette clear` restores defaults.
- `ink fgr[,bgr]` sets console colours; graphics commands use `ink c` as a
  modifier. Drawing state persists across commands until the screen is cleared.

## Graphics objects

Graphics data lives in `graphics.gfx` (conventional name) holding up to 256
objects:

| Index | Object | Flip support |
|-------|--------|--------------|
| 0-127 (`$00-$7f`) | 16x16 tiles | horizontal |
| 128-191 (`$80-$bf`) | 16x16 sprites | horizontal and vertical |
| 192-255 (`$c0-$ff`) | 32x32 sprites | horizontal and vertical |

Create blank PNG templates with `createblanks.zip`, edit `tile_16.png`,
`sprite_16.png`, and `sprite_32.png` (magenta is transparency in tiles), then
compile with `makeimg.zip` to `graphics.gfx`. Load at runtime with
`gload "graphics.gfx"`, or include `graphics.gfx@ffff` in a `.neo` package.

Tilemaps occupy ordinary 65C02 memory:

| Offset | Contents |
|--------|----------|
| 0 | Format ID `1` |
| 1 | Width in tiles |
| 2 | Height in tiles |
| 3.. | One tile number per cell |

Tile numbers `$f0` is transparent and `$f1-$ff` are solid blocks in the
current palette colour.

## Drawing commands

Commands: `move`, `plot`, `line`, `rect`, `ellipse`, `image`, `tiledraw`,
`text`. Modifiers can be chained in any order:

| Modifier | Meaning |
|----------|---------|
| `from x,y` | Set the origin; optional and repeatable |
| `to x,y` | Draw at / to absolute x,y |
| `by x,y` | Draw at / to an offset from the current position |
| `x,y` | Move the current position without drawing |
| `ink c` | Draw in colour c |
| `ink a,x` | AND colour with a, XOR with x |
| `solid` | Fill rectangles/ellipses; black background for text/images |
| `frame` | Outline only |
| `dim n` | Scale for TEXT/IMAGE/TILEMAP; tiles only 1 or 2 (16 or 32 px) |

Examples from upstream examples:

```basic
line 0,0 to 100,10 to 120,120 to 0,0        ' triangle outline
rect 0,0 ink 4 frame to 319,239
rect xo+x*size,yo+y*size ink rand(8) solid by size-1,size-1
text "Hello" to 10,10 text "Goodbye" dim 2 to 100,10
image 4 dim 2 to 10,10 image 192,3 dim 1 to 200,10
plot ink rand(16) to rand(320),rand(240)
```

`IMAGE` draws a tile/sprite image onto the screen like `LINE`; it does not
create a movable sprite. The optional flip argument is 0 none, 1 horizontal,
2 vertical, 3 both.

Tilemaps:

```basic
tilemap map,xo,yo
tiledraw 10,20 to 240,210
```

`point(x,y)` reads a screen pixel colour; `spoint(x,y)` reads the sprite layer
colour index (0 = transparent). `cls` clears the graphics screen but not
sprites.

## Sprites

```basic
cls:sprite clear
sprite 1 image $c1 to 32,32
x = 20
repeat
    x = x + 1:sprite 1 image $c0 to x,100
until x >= 300 | hit(1,2,32)
```

- `sprite n` selects the working sprite (up to 128, numbered 0-127).
- Options: `image n`, `to x,y`, `by x,y` (offset from the last `to`, useful for
  attached sprites), `flip n` (bit 0 horizontal, bit 1 vertical),
  `anchor n`, `hide`, `show`.
- `sprite clear` resets and removes all sprites. `CLS` does not do this.
- Sprite 127 is the turtle sprite while turtle graphics is enabled; otherwise
  it is usable normally.
- Sprites are drawn in software by the Pico: more sprites slow the system, and
  current XOR drawing causes visual artefacts on overlap. Do not rely on
  overlap appearance.
- `spritex(n)` / `spritey(n)` read sprite positions; `hit(a,b,d)` tests centre
  distance. Tune the collision distance experimentally for game feel; for two
  32x32 sprites a starting value is 32.

## Turtle graphics

Uses sprite 127 and is intended for education (deliberately slowed):

| Command | Effect |
|---------|--------|
| `forward n` | Move n pixels forward |
| `left n` / `right n` | Rotate at the current position |
| `penup` / `pendown [n]` | Stop / start drawing, optionally in colour n |
| `turtle home` | Reset to home position facing up |
| `turtle hide` / `turtle show` | Visibility |
| `turtle fast` | Full speed |

## Sound

Four channels, 0-3, square wave or white noise:

```basic
sound clear                 ' reset everything and empty all queues
sound 0 clear               ' reset one channel
sound 0,440,200             ' channel, frequency Hz, duration
sound 0,440,200,15          ' optional frequency slide per tick
sound 0 clear 440,200       ' mixed clear + note is supported
noise 0,1000,10             ' white noise variant of SOUND
sfx 0,8                     ' predefined sound effect, played immediately
```

Notes queue in the background as earlier notes finish, so a whole phrase can
be queued at once. `SFX` clears the channel first and plays immediately.
`notes(c)` reports outstanding notes on channel c (0 when silent).

Upstream says duration is in centiseconds; a source comment in the firmware
says milliseconds. Verify on hardware/emulator if exact timing matters.
