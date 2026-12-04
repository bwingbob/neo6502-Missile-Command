# Porting NeoBasic to C

This is a practical mapping guide, not an automatic translator. Port the
structure deliberately: keep the BASIC source as the behavioural reference,
replace one subsystem at a time, and compare against the BASIC build.

`missile_command.bsc` in the project root is the current large example. It uses
a bitmap-first design, one sprite, a 4 cs simulation clock, fixed-point
motion, optional blitter scenery caching, and a lot of direct API/`poke` work.

## Mapping table

| NeoBasic | C equivalent |
|----------|--------------|
| `proc Name(args)` / `call Name(args)` | `static void name(args)` / `name(args)`; declare prototypes |
| `if ... / else / endif` | `if (...) { } else { }` |
| `for i = a to b` / `downto` | `for (i = a; i <= b; ++i)` / `for (i = a; i >= b; --i)` |
| `repeat ... until cond` | `do { ... } while (!(cond));` |
| `while cond ... wend` | `while (cond) { ... }` |
| `dim a(n)` | `static int16_t a[n + 1];` (indexes 0..n) |
| `and`, `or`, `not` | `&&`, `||`, `!` (logical) or `&`, `|`, `~` (bitwise) |
| `\`, `%` | `/` on integers, `%` |
| `true` / `false` | `1` / `0` |
| `ink fg,bg` | `neoSetTextColour(fg, bg)` |
| `cls` | `neoCls()` (also clears graphics and resets draw defaults) |
| `cursor x,y` | `neoSetCursor(x, y)` |
| `print expr` | `printf(...)` / `putchar()` |
| `input` / `inkey$()` | `getchar()` / `neoReadChar()` |
| `key(code)` | `neoKeyStatus(code)` (USB HID code) |
| `joypad(dx,dy)` | `neoController()` bits or `neoControllerRead(0)` |
| `mouse`, `mouse hide`, `mouse x,y` | `neoMouseState()`, `neoMouseShow(0)`, `neoMouseMove()` |
| `time()` | `neoGetTimer32()` or `apiGetSysTimer16()`; 100 Hz (centiseconds) |
| `frame` counter | `neoFrameCount()` (v-blank count) |
| `exists("f")` | `access("f", 0) == 0` or `fopen` probe |
| `open input #n,"f"` | `FILE *f = fopen("f", "r")` |
| `print #n, ...` | `fprintf(f, ...)` |
| `gload "graphics.gfx"` | group 3 function 2 load with destination `$FFFF` |
| `sprite clear` | `neoSpritesReset()` |
| `sprite 0 image $80 anchor 5 to x,y` | `neoSpriteSet(0, x, y, 0, 0, 5)` |
| `peek(addr)` / `poke addr,v` | `*(volatile uint8_t *)addr` |
| `doke addr,v` | write low byte then high byte, or a 16-bit volatile pointer |
| `alloc(n)` | `static uint8_t buf[n];` or `malloc(n)` |
| `sys addr` | inline assembly or a typed function pointer; avoid unless needed |
| `end` / quit | `return 0;` / `exit(0)` (returns to NeoBASIC) |

NeoBasic arrays are 0-based. `dim a(n)` creates indices `0..n`, so a C array
needs `n + 1` elements. Procedure parameters are by value by default; use a
pointer parameter in C when the procedure must write back.

## Types and arithmetic

NeoBasic numbers are not C `int`. Decide the required range before porting:

- Use `uint8_t` for palette indexes, controller bits, counters that wrap at 255.
- Use `int16_t` for screen coordinates and most game state.
- Use `uint16_t` for addresses, timers under 655 s, and fixed-point values.
- Use `int32_t`/`uint32_t` for scores, timestamps, and products that exceed
  16 bits.

C `int` is 16-bit on cc65. A multiplication of two 16-bit values can overflow
before you assign it to a 32-bit variable:

```c
int32_t area = (int32_t)w * (int32_t)h;   /* cast before multiplying */
```

BASIC's `/` is floating point. Do not port float maths to C unless you link a
floating-point library; use fixed point instead. A common pattern is 8.8:

```c
int16_t x_fixed;                 /* pixels << 8 */
x_fixed += speed_fixed;
int16_t x = x_fixed >> 8;
```

`missile_command.bsc` uses `velocity*256` and separate remainder variables for
exactly this reason. Keep the fixed-point scale explicit in field names.

## Time and the simulation clock

NeoBasic `time()` is centiseconds, matching the firmware's 100 Hz timer. The
BASIC game runs its simulation on a 4 cs tick and catches up with elapsed ticks
so a slow render does not change game speed.

Port that structure literally:

```c
uint32_t last = neoGetTimer32();
while (!quit) {
    uint32_t now = neoGetTimer32();
    while ((uint32_t)(now - last) >= 4) {
        simulate_tick();
        last += 4;
    }
    poll_input();
    draw();
}
```

Do not replace the fixed tick with one simulation step per rendered frame; that
is the bug the BASIC comments call out. Use unsigned subtraction for timer
wrap-around. `neoFrameCount()` is the render clock, not the simulation clock.

## Console, graphics, and sprites

- `ink`/`paper` values are masked to four bits by the firmware. `INK_*` and
  `PAPER_*` constants are convenient but `PAPER_BLACK_TRANSP` reads back as 0.
- `cls`/`neoCls()` clears the console and graphics memory and resets graphics
  defaults; it does not clear sprites.
- Graphics text is pixel-positioned in C. BASIC's graphics text may use its own
  coordinate convention; check the firmware rather than assuming cell units.
- BASIC image IDs and C sprite IDs differ. BASIC `sprite image $80` means
  "16x16 sprite 0"; C `neoSpriteSet(..., image=0, ...)`. BASIC `$C0` means
  "32x32 sprite 0"; C uses `image = 0 | NEO_SPRITE_32`.
- `sprite clear` maps to `neoSpritesReset()`, not `neoCls()`.
- `gload "graphics.gfx"` loads the image bank into firmware graphics memory.
  In C use group 3 function 2 with destination `$FFFF`; see
  `references/graphics.md`. Without that load, sprite/image IDs are invalid.

## Mouse and keyboard

The BASIC source stores HID codes explicitly:

```basic
key.left = 80: key.right = 79: key.up = 82: key.down = 81: key.fire = 29
```

These are the same values the C `NEO_KEY_*` constants use (`80 = 0x50` left,
`79 = 0x4F` right, `82 = 0x52` up, `81 = 0x51` down, `29 = 0x1D` Z). Add a
`NEO_KEY_Z` define if you need the fire key by name.

Poll both sources in the same order as BASIC if the behaviour matters:

1. `neoKeyStatus()` for held movement/fire keys.
2. `neoMouseState()` for absolute aiming; ignore the first sample if the BASIC
   code does (`mouse.last.x = -1` sentinel).
3. `neoReadChar()` for queued ASCII/quit events.

A mouse press and a key press can arrive in the same frame. The BASIC code
debounces by remembering `fire.was`; port that state variable, do not fire once
per poll.

## Blitter and direct API work

`missile_command.bsc` contains a hand-written `Blit.Wait` and `Blit.Simple`:

```basic
proc Blit.Wait()
    repeat
        while peek($ff00):wend
        poke $ff01,1:poke $ff00,12
        while peek($ff00):wend
        if peek($ff02) <> 0 ...
        busy = peek($ff04)
    until busy = 0
endproc
```

In C:

```c
static uint8_t blit_wait(void)
{
    while (neoBlitterBusy()) { /* DMA still running */ }
    return NEO_ERR;
}
```

But note the order: BASIC first waits for the command latch, issues function 1,
waits for acceptance, checks `$FF02`, then reads the busy byte. The starter's
`neoBlitterBusy()` issues the call and returns `NEO_GET8(0)`; check `NEO_ERR`
separately if you need error reporting.

For a complex blit, build the 12-byte descriptor in CPU RAM exactly as the
BASIC code does with `poke`/`doke`. Use a `uint8_t area[24]` and helper
functions rather than a C struct, so you control every byte and avoid padding.
The two descriptors are adjacent; `src = area`, `dst = area + 12`.

Direct `poke $ff04`/`doke $ff05` in BASIC is the same as `NEO_SET8`/`NEO_SET16`
in C. Prefer the typed wrappers once they are verified; keep direct writes only
where the wrapper does not yet cover the call.

## Porting order for a game

1. **Skeleton** — console output, version/timer, clean exit back to BASIC.
2. **Data and constants** — replace BASIC globals with a `Game` struct or
   file-scope statics; convert arrays and fixed-point scales.
3. **Input** — mouse, held keys, quit; print debug values through `printf`.
4. **Static scene** — load `graphics.gfx`, draw ground/cities/base, compare a
   screenshot against BASIC.
5. **Simulation** — fixed 4 cs tick, missiles, explosions, collisions; test
   with no rendering to isolate logic.
6. **Rendering** — trails, crosshair sprite, score text; check layer order.
7. **Optimisation** — blitter scenery cache, round-robin updates, overload
   limits. Only optimise after the straightforward port is correct.

Keep a BASIC build and a C build side by side. Run the same input script in the
emulator and compare screenshots or decoded console text. A C port that looks
plausible but changes the tick rate or input debounce is still a regression.

## Language traps when translating

- `and`/`or` in BASIC may be bitwise or logical depending on context. Read the
  surrounding code; in C use `&`/`|` for masks and `&&`/`||` for conditions.
- BASIC `true` is `-1` (all bits set) in many dialects. In C use `1` for a
  boolean and `0xFF`/`0xFFFF` for a mask.
- Integer division truncates toward zero in C; check BASIC's behaviour for
  negative values before porting collision or scoring code.
- A `FOR` loop in BASIC evaluates its bounds once. A C `for` re-evaluates the
  condition every iteration; cache changing bounds if needed.
- Do not name a C variable `and`, `or`, `not`, `int`, `long`, or `static`; these
  are keywords. Rename BASIC fields such as `base.hit.timer` to
  `base_hit_timer` (C has no dots in identifiers).
- Keep `uint8_t` arithmetic explicit. `uint8_t x = 250; x += 10;` wraps at 255
  in C, whereas BASIC may promote to a wider number.
- `printf` is not a drop-in for BASIC `print` formatting: BASIC may insert
  spaces or format numbers differently. Match the visible output deliberately.
