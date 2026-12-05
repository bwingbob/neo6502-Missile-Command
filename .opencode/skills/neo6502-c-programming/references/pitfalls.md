# Pitfalls, stale documentation, and traps

Each entry says what goes wrong and what the firmware source actually does.
"Verified" means observed in this project's compiler or emulator, not just read.

## Build and toolchain

### Using the firmware repo as an SDK

The `paulscottrobson/neo6502-firmware` repo is an RP2040 firmware source tree.
The 6502 side cannot link its `.cpp` files, and its `examples/c/old-c.zip` is not
the current cc65 runtime. Use `PeteGollan/Neo6502-programs` for `crt0.o`,
`none.lib`, `api.lib`, headers, and `neo6502.cfg`. Use the firmware repo to read
what the API does.

### `api.lib` is much smaller than it looks

`Neo6502_libs/api.lib` contains only these helpers:

```text
apiDelay10ms              apiKeyWait
apiGetInkPaperColour      apiRand16
apiGetSysTimer16          apiSetCursorPos
apiHideCursor             apiSetInkPaperColour
apiShowCursor             apiPlaySoundEffect
```

There are no `api*` graphics, sprite, mouse, or blitter wrappers. If a reference
or example calls one, it is hand-written application code, not library code. The
starter's `neo6502_api.c` supplies its own typed wrappers.

### `-t none` without the Neo6502 library path

`-t none` selects cc65's generic runtime ABI. If you omit
`--lib-path .../Neo6502_nonelib`, the linker uses cc65's stock `none.lib`; the
program links but has no Neo6502 console/file drivers and does not return to
BASIC the same way. Pass both `-t none` and the Neo6502 `--lib-path`.

### `--static-locals` makes functions non-reentrant

`--static-locals` moves ordinary locals to static storage. It is used by the
upstream examples and the starter for size/speed, but two calls to the same
function share locals. Do not add recursion, interrupts, or reentrant callbacks
without removing the flag or rewriting the function.

### Cl65 version text

Some cc65 builds print the version to stderr, so a naive `cl65 --version` capture
looks empty. Redirect `2>&1` when checking the version. The verified build here
used cc65 V2.19 Git 0264732.

### Packaging the wrong file

`main.nee` is a raw binary. The emulator needs `main.neo`, produced by
`exec.zip`:

```sh
python3 exec.zip main.nee@800 run@800 -omain.neo
```

`main.nee@800` is the input and load address; `run@800` is the exec address.
Passing `-omain.neo` after the addresses matters; `exec.zip` writes the file
named by `-o`.

### Running a `.neo` with a raw-loader suffix

```sh
neo main.neo@800 cold        # wrong
```

This strips the `.neo` header and loads the container bytes (including the
header) at `$0800`. Use `neo main.neo`. `@page exec` is for BASIC sources.

## API mechanics

### Caching the command block

Without `volatile`, the optimiser may cache `$FF00-$FF0B` reads or reorder
writes. The command byte can change asynchronously when the firmware accepts the
call. Use `volatile uint8_t *` accessors for every command-block access.

### Writing the group too early

The trigger is the write to `$FF00`. If you write the group before the function
or parameters, the firmware runs with stale values. Order: parameters, function,
then group. The starter's `NEO_CALL` macro does this.

### Sound group: silent failures and appends (verified at runtime)

Group 8 (sound) has version-dependent holes that fail *silently*:

- **Fn 7 (queue with waveform type + volume) can be ignored** by an
  emulator build: no queue entry, no DERROR, no crash. Verify with
  `neoSoundStatus` (fn 6, returns the queued-note count) before
  relying on it; `neoQueueSound` (fn 4) is the portable path.
- **Built-in SFX presets are version-dependent.** This build accepts
  presets 0x00..0x13 only; `EXPL_MEDIUM/SHORT` (0x14+) and the
  `LASER_*` presets leave the queue empty. `EXPL_LONG` (0x13) is a
  single note. Do not assume the header's full list exists.
- **PlaySound/QueueSound append** to a channel's queue, they do not
  clear it. To replace a channel's sound, `neoResetChannel` (fn 2)
  first - otherwise a busy channel builds a multi-second backlog.
- The engine **wraps slide frequency through 100..1200 Hz**, so a
  sustained slide tone repeats: a descending tone becomes an
  arcade-style siren for free.
- Counts read via `neoSoundStatus` are **time-dependent** while notes
  decay; for an assertion, reset the channel immediately before the
  call whose state you read.

Writing the group returns after the firmware latches the command; it does not
mean an asynchronous transfer finished. The blitter is the main case: poll group
12 function 1 (`neoBlitterBusy()`) until it returns 0 before reading the
destination. The API listing's busy wording is accurate; application code often
forgets it.

### Treating `$FF02` as always an error

`$FF02` is `DERROR`, but some functions use parameter bytes for results and do
not set an error. Read the function's source. Examples:

- `neoReadChar()` returns the ASCII in P0; 0 means no key.
- `neoConsoleStatus()` uses P0 for availability (`$FF` available, 0 empty).
- `neoReadPixel()` returns the colour in P0.
- `neoGetScreenSize()` returns width/height in P0/P1.
- `neoSpriteCollision()` returns the boolean in P0.

### Assuming parameter 0 is always the result

Each function has its own layout. Sprite set uses P0 for the ID, so x is P1/P2
and y is P3/P4. Graphics text uses P0/P1 for x/y and P4/P5 for the string
pointer. Mouse state uses P0-P5. Read the dispatcher or the wrapper.

### Pointer width and endianness

6502 pointers are 16-bit little-endian. Write the low byte before the high byte,
or use a 16-bit helper. `NEO_SET16(i, value)` in the starter does this. Do not
pass a C pointer through two unrelated parameter bytes in the wrong order.

### Group 4 is a register coprocessor

The maths group does not follow the `$FF00` parameter-block convention. Its
functions read and write "registers" through a separate mechanism. The random
integer function uses register 1, not P0/P1. Use `apiRand16()` or the cc65
library instead of poking group 4 directly.

## Documentation vs firmware

### Console screen size parameter order

Some API listings say function 9 returns height then width. The firmware's
`CONGetScreenSizeChars` writes width first, height second. The starter prints
`53x30` and verified it. If you see swapped dimensions, trust the firmware.

### Graphics text is pixel-positioned

The API listing calls function 5,6 "draw text at screen character cell". The
current firmware calls `GFXScaledText` with pixel coordinates and advances 6
pixels per glyph (times draw size). Use `neoDrawText(x, y, "...")` with pixel
coordinates. Converting from console columns multiplies by 6 and 8, but the
console is horizontally centred, so the offset is not simply `x*6`.

### Sprite size is image bit 6, not flags bit 0

The API listing says "bit 0 of flags specifies 32 bit sprite". `SPRUpdate()` in
current firmware sizes from the image parameter (`image & 0x40`) and reads only
parameters P0..P7; there is no flags parameter slot. For group 6:

- 16x16: `image` 0..63
- 32x32: `image = id | 0x40`, giving 0x40..0x7F

Graphics function 7 uses a different ID mapping (`$80-$BF` 16x16 sprites,
`$C0-$FF` 32x32 sprites). Do not mix the two.

### `PAPER_BLACK_TRANSP` is not transparent

`CONSetForeBackColour` masks both values with `0x0F`. `PAPER_BLACK_TRANSP`
(`0x90`) becomes palette index 0 (black). Printing a console cell writes both
foreground and background pixels into graphics memory; it does not preserve
what was underneath. Use it to make cells black, then draw graphics after the
text. It is "transparent" only because black matches a black-cleared graphics
layer.

### `neoCls()` clears more than the console

`CONClearScreen` clears the console, clears the graphics framebuffer to the
current paper colour, homes the cursor, resets graphics defaults, and restores
the cursor. It does not clear sprites. Use `neoSpritesReset()` for those. Do not
call `neoCls()` after drawing graphics you want to keep.

### Graphics defaults are reset by `neoCls()`

`GFXResetDefaults()` sets AND=0, XOR=7, solid=0, size=1, flip=0. If you set a
drawing colour before `neoCls()`, you must set it again afterwards. The starter
does this deliberately.

### `neoReadPixel` masks the high nibble when sprites are active

`GFXPlotPixel` preserves the high nibble when `SPRSpritesInUse()` is true. The
read-pixel function masks the result with `0x0F`. If you compare a full byte,
you may see a sprite nibble that the read call hid, or vice versa.

### `GFXDrawImage` needs a loaded graphics bank

Image drawing uses `gfxObjectMemory`, a separate 32 KB firmware array, not 6502
RAM. Without loading `graphics.gfx` (or another bank), IDs are invalid and
nothing draws. Use group 3 function 2 with destination `$FFFF`, or the BASIC
`gload`. The starter does not load a bank; its image wrapper is therefore
compile-only.

### Default palette is Pico-8

Entries 0..15 are black, red, green, yellow, dark blue, dark purple, blue, white,
solid black, dark grey, dark green, orange, brown, lavender, light peach, light
grey. Do not assume BBC or VGA colours. Console `INK_*`/`PAPER_*` values are
four-bit indexes into this palette.

### Sprite collisions require both sprites visible

The collision compares squared centre distance and returns false unless both
sprites are visible. Hiding a sprite disables its collisions. `neoSpritePos()`
returns centre coordinates even when a non-centre anchor is used.

## C and runtime traps

### `int` is 16 bits

cc65 `int` is 16-bit, `long` is 32-bit. Multiplication of two 16-bit values
overflows before assignment to a `long`. Cast before multiplying:

```c
int32_t area = (int32_t)w * (int32_t)h;
```

Use `uint16_t` for addresses and screen coordinates, `uint32_t` for scores and
timestamps.

### The stack is 1 KB

The linker config sets `__STACKSIZE__ = $0400`. Deep recursion, large local
arrays, and `printf` with many arguments can overflow it. `--static-locals`
moves ordinary locals but not arrays or recursion. Check `main.map` and increase
the stack only if RAM allows.

### No floating-point `printf` by default

`%f` is not available in the minimal link. Avoid floats, or link the appropriate
cc65 library and check size. Port BASIC floating-point maths to fixed point. A
common scheme is 8.8: `value << 8` with `value >> 8` to recover pixels, which is
what `missile_command.bsc` does.

### `printf` is costly

`printf` pulls in formatting code and uses stack. For a tight game loop use
`putchar`, `cputs`, or direct `neoWriteChar`. Keep debug prints out of the final
hot path.

### Locale and character codes

The console uses the firmware's own font and character mapping. ASCII letters,
digits, and common punctuation are safe. Bytes 192..255 are user-defined
characters (UDGs). Do not assume a full Unicode/locale mapping.

### `getchar()` blocks and echoes

`getchar()` waits for a key and echoes it, showing the cursor. `neoReadChar()`
polls without blocking and without echo. Games should use the polling form;
line-oriented prompts can use `getchar()`.

### Two different keyboard numbers

`neoReadChar()` returns ASCII. `neoKeyStatus()` takes USB HID usage codes
(`0x04` = A, `0x28` = Enter, `0x29` = Escape, `0x50` = Left). The emulator's
scripted key injection uses SDL/virtual-key numbers, which are different again.
Do not compare one against the other.

### No automatic command-line arguments

There is no Unix loader handing `argc`/`argv` to `main`. Implement argument
loading yourself from the emulator or a config file if needed. `int main(void)`
is the safe signature.

### File I/O goes to the emulator storage root

`fopen` paths are relative to the emulator's storage directory (`storage/` in
this project). A file written during one run may persist. Clean test files
deliberately, and do not write into the skill or source directories.

### POSIX calls are not guaranteed

`none.lib` supports stdio (`fopen`/`fread`/`fwrite`/`fgets`/`fputs`/`fseek`/
`remove`/`rename`/`mkdir`/`chdir`/`opendir`). It does not provide a general
POSIX layer. Prefer stdio over raw file descriptors unless you have checked the
runtime.

## Upstream header traps

### `API_FN_SYSTEM RESET`

`Neo6502inc/neo6502.h` contains:

```c
#define API_FN_SYSTEM RESET 7
```

which does not expand to a usable function number. Do not use it. System reset
is group 1, function 7; write it directly if you truly need a reset.

### Duplicate constants when mixing headers

The upstream header defines groups 1, 2, 3, 4, and 8. The starter defines the
missing graphics, sprite, controller, mouse, and blitter names under `#ifndef`
so a newer upstream header can override them. If you copy constants, keep the
guards or you will get redefinition errors.

### `neo6502.h` is not the full API

It documents a useful subset but is not a complete machine-readable spec. The
firmware `.inc` dispatchers and C/C++ implementations are the source of truth
for parameter order, result bytes, and edge cases. The starter's
`neo6502_api.h` was assembled from both.

## Emulator traps

### ESC exits the emulator unless launched with `keys`

By default the emulator treats a bare ESC keydown as "exit the emulator"
(`sys_processor.cpp`/`gfx.cpp`: ESC exits when the debugger keys are
disabled; with the `keys` loader argument ESC reaches the program and only
Ctrl+ESC exits). Games that quit on ESC — this includes
`missile_command.bsc` and its C port — must be launched with `keys`, e.g.
`neo mc.neo keys`. The smoke script's `-Keys` switch adds it.

### Window not found

The Windows script searches `$env:NEO_SMOKE_EMULATOR`, then
`..\..\..\..\neo6502\neo.exe`, `%USERPROFILE%\Documents\neo6502\neo.exe`,
`%USERPROFILE%\neo6502\neo.exe`, and `C:\neo6502\neo.exe`. If your binary is
elsewhere, pass `-Emulator` or set the environment variable.

### PowerShell `-File` and repeated `-Expect`

With `powershell -File script.ps1`, repeated `-Expect 'a' -Expect 'b'` does not
bind correctly, and a comma list `-Expect 'a','b','c'` arrives as one string.
Use `-Command` with `& 'script.ps1' ... -Expect 'a','b','c'`, or put the
invocation inside another `.ps1` (as `templates/starter/smoke-test.ps1` does).

### Script execution policy

Run PowerShell scripts with:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File script.ps1
```

### Decoder palette and geometry

The decoder expects a specific fg/bg and console origin. The Windows emulator
here uses `204,204,204` on `0,0,68` at `x0=27 y0=60 cw=18 ch=24` for scale 3.
Other builds differ. If decoded text is empty or reversed, capture the PNG and
adjust `-Fg`, `-Bg`, or the geometry rather than assuming the program failed.

### Arrow keys and the extended-key bit

Windows reports arrows, Ins/Del/Home/End/PgUp/PgDn as **extended keys**
(`lParam` bit 24). Posting `WM_KEYDOWN` without that bit is not seen as an
arrow key by SDL, so the firmware's HID state array never updates and
`neoKeyStatus(0x50)` stays 0. `neo_c_smoke.ps1` sets the bit for those key
names automatically; custom `WM_KEYDOWN` injection must do the same. Space
and letters are not extended and work without it.

### Mouse injection

`WM_MOUSEMOVE`/`WM_LBUTTONDOWN` posted to the emulator window are processed
by SDL, but `HWUpdateMouse` samples `SDL_GetMouseState` — the real cursor —
and maps it through the centred display rect: firmware =
`(client - rectOffset) / SCALE`. Live cursor events race injected ones, so
assert ranges, clamps, and button bits rather than exact coordinates. A
`WM_MOUSEMOVE` outside the display rect is ignored entirely, so a click
injection needs a prior move to a position inside it.

### Line rasterizer uses floating-point accumulation (EFLA)

The firmware draws lines with the EFLA algorithm (`efla.cpp`), accumulating
`shortLen/longLen` in `double`. IEEE rounding shifts where each y-step
lands: the ridge segment `(0,200)->(40,196)` steps to `y=199` at `x=11`,
not `x=10`. When asserting pixels on a drawn line, probe mid-block pixels
or endpoints, not step boundaries; BASIC and C get identical output
because both go through the same firmware routine.

### Testing a program's statics with `#include "main.c"`

The flow harness pattern: a test main can drive the game's *static*
functions (which are unreachable from outside) with
`#define main game_main_unused` / `#include "main.c"` / `#undef main`,
then define its own `main`. The game's real flow runs verbatim and the
harness injects state at chosen points. Costs one unused function in
the binary. (`c/flowtest.c` in the missile_command port does this.)

### Frame counters and burst timing

`neoFrameCount()` (group 5 fn 37) behaved inconsistently as a burst
timer in the Windows emulator (a 10-unit reading for a run that later
failed to reach 30 units after 100+ cycles). For measuring elapsed
time, use the 100 Hz timer (`neoGetTimer32`) with a window long enough
to resolve: an *empty* frame fits under the 1 cs resolution (every
reading rounds to 0), but a loaded frame (~10 cs in the missile
command port) resolves fine. Keep the frame counter on the unverified
list for timing use.

### Crosshair sprite occludes console glyphs

The crosshair sprite renders over the console cells near the aim point
(sprites composite above the text layer), and its `$80`/`$81` blink
frames occlude different pixels. Console assertions on cells near the
aim position (e.g. the `ABM ...` status row when the aim sits at
`(8,8)`) can flake with the blink phase. Assert rows away from the aim,
or accept one retry; a flaked status row is not a program bug.

### Never pipe program input to emulator stdin

The emulator reads SDL keyboard events. Piping stdin does nothing useful and can
hide the real problem. Use `xdotool` (Linux) or `PostMessage` (Windows).

### Generated artefacts

`*.nee`, `*.neo`, `*.map`, `*.o`, screenshots, `decoded.txt`, emulator logs, and
`storage/` are build/run outputs. Do not hand-edit or commit them. The starter's
`.gitignore` covers the local ones.

## NeoBasic-to-C porting traps

- BASIC `and`/`or` may be bitwise or logical depending on context. Use `&`/`|`
  for masks and `&&`/`||` for conditions.
- BASIC `true` is often `-1`; C uses `1`. Do not store a BASIC boolean in a
  `uint8_t` and expect `0xFF`.
- BASIC arrays are 0-based; `dim a(n)` needs `n + 1` C elements.
- C promotes `uint8_t` arithmetic to `int`, then truncates on assignment; BASIC
  may keep a wider value. Be explicit about wrap.
- `for` loop bounds are evaluated every iteration in C; cache a changing bound.
- Fields like `base.hit.timer` are not valid C identifiers; rename to
  `base_hit_timer`.
- Do not replace a fixed simulation tick with one step per render frame. Use the
  100 Hz timer and catch up, as `missile_command.bsc` does.
- BASIC's graphics text coordinate convention may differ from C's pixel
  convention. Check the firmware function you are calling.
