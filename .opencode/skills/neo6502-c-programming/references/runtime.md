# Runtime, memory, standard I/O, and timing

## What `none.lib` provides

PeteGollan's `Neo6502_nonelib/none.lib` is a replacement for cc65's generic
`none` runtime. It contains:

- `crt0.o` — startup, data/BSS initialisation, stack setup, and return to
  NeoBASIC on exit.
- `_write`, `_read`, `_open`, `_close`, `_lseek` — bridge functions from cc65's
  standard C library to firmware API group 2 (console) and group 3 (file I/O).
- The normal cc65 `none` library objects (`printf`, `malloc`, string/math
  helpers, `div`/`mod` helpers, etc.).

`Neo6502_libs/api.lib` adds the higher-level helpers declared in
`neo6502apilib.h`:

```c
void apiHideCursor(void);
void apiShowCursor(void);
void apiDelay10ms(uint16_t t);
unsigned char apiKeyWait(void);           /* no echo, no cursor */
uint16_t apiRand16(void);
void apiGetInkPaperColour(uint8_t *fg, uint8_t *bg);
void apiSetInkPaperColour(uint8_t fg, uint8_t bg);
void apiSetCursorPos(uint8_t x, uint8_t y);
void apiPlaySoundEffect(uint8_t channel, uint8_t effect);
uint16_t apiGetSysTimer16(void);
```

`none.lib` also supplies `get_morpheus_vers()` and the
`struct morpheus_vers { uint8_t major, minor, patch; }` used by the upstream
test programs.

## Startup and exit

`crt0.o` is linked through `STARTUP` from `neo6502.cfg`. It:

1. Sets the 65C02 stack pointer to the top of the 1 KB `__STACKSIZE__` area.
2. Clears `BSS` and copies initialised `DATA` from `RODATA`.
3. Calls `main()`.
4. On return (or `exit()`), returns to the NeoBASIC prompt.

This return-to-BASIC behaviour was verified in the emulator: after the starter
waited for a key, the console showed `Welcome to NeoBasic`. Do not install your
own reset vector or jump to `$0800`; the `.neo` header already starts the
program.

`main` should be `int main(void)` (or take `argc`/`argv` only if you implement
argument loading yourself; the emulator does not provide a Unix command line).
`putchar`, `printf`, `getchar`, `fopen`, and the other standard functions are
available without extra initialisation.

## `.nee` and `.neo`

| File | Meaning |
|------|---------|
| `main.nee` | Raw linked 6502 binary. Not directly bootable by the emulator. |
| `main.neo` | `exec.zip` container with load address and exec address. |

The starter's `.neo` header records load `$0800`, exec `$0800`. The emulator's
`file@address` suffix is for raw files: `main.neo@800` strips the header and
loads the whole container at `$0800`, which is wrong. Use `neo main.neo`.

## Memory map as seen by C

| Region | Use |
|--------|-----|
| `$0000-$00FF` | 6502 zero page; cc65 allocates its own ZP variables here |
| `$0800-$F5FF` | Program `STARTUP`, `CODE`, `RODATA`, `DATA`, `BSS`, heap, stack |
| `$F600-$FEFF` | Outside the starter's configured RAM area; do not assume it is yours |
| `$FF00-$FF0B` | Firmware API command block |
| `$FF00` group write | Starts an API call |

The linker config gives the program one contiguous RAM region of `$EE00` bytes
from `$0800`. C pointers are 16-bit; a `const char *` is a CPU address, not an
RP2040 address. When the API asks for a "memory address" (graphics text,
blitter source, hotkey strings), it means a 6502 address in this range unless a
page byte explicitly selects video or graphics RAM.

Do not place buffers at fixed addresses without checking `main.map`. cc65 owns
zero page and assigns `ZEROPAGE`, `EXTZP`, `DATA`, `BSS`, and the stack. A
hard-coded buffer that overlaps them will corrupt the runtime. If you need a
fixed address, reserve it in a custom config and keep it out of the C segments.

The C stack is only 1 KB by default. Deep recursion, large local arrays, and
`printf` with many arguments can overflow it. `--static-locals` moves ordinary
locals out of the stack, but arrays and recursion still need care. Increase
`__STACKSIZE__` only after checking that the map still fits.

## Console I/O

The console is character-cell based. The verified starter uses:

```c
printf("Neo6502 C starter\n");
putchar('\n');
int c = getchar();          /* waits, echoes, shows cursor */
```

`getchar()` reads the console queue and is suitable for prompts and line input.
For games, `neoReadChar()` polls without blocking:

```c
uint8_t c = neoReadChar();  /* 0 = no key, otherwise ASCII */
if (c) { /* handle */ }
```

`neoConsoleStatus()` returns non-zero when a key is waiting. The firmware's
`KBDIsKeyAvailable()` result is written as `$FF` (available) or `$00` (empty).

Useful control codes (from the Neo6502 console):

| Code | Effect |
|------|--------|
| `12` (`\f` / `0x0C`) | clear screen (upstream examples use `putchar(12)`) |
| `10` (`\n`) | newline |
| `13` (`\r`) | carriage return |
| `8` (`\b`) | backspace |
| `9` (`\t`) | tab |

Console colours are `INK_*` and `PAPER_*` constants from `neo6502.h`. The
`PAPER_BLACK_TRANSP` value `0x90` is passed to `CONSetForeBackColour`, which
masks both values to four bits; paper becomes palette index 0 (black). It is
"transparent" only against a black graphics layer: printing always writes the
paper pixels, so it does not preserve graphics content under a character cell.
The starter sets it before `neoCls()` so the cleared console and graphics share
a black background, then draws graphics after the text.

`neoCls()` clears the console **and** the graphics framebuffer, resets the
graphics drawing defaults, and homes the cursor. It does not remove sprites;
use `neoSpritesReset()` for those. The starter sets its text colour before
`neoCls()` so the graphics memory is cleared to the intended paper value, then
sets graphics defaults before drawing.

## File I/O

Use normal C stdio. The drivers are in `none.lib`; no Neo6502-specific calls are
needed for ordinary files:

```c
#include <stdio.h>

FILE *f = fopen("save.dat", "w");
if (!f) { /* errno / strerror(errno) */ }
fprintf(f, "%u\n", score);
fclose(f);
```

Upstream `Test-CC65-IO.c` exercises `fopen`, `fclose`, `fgetc`, `fputc`,
`fgets`, `fputs`, `fread`, `fwrite`, `fseek`, `ftell`, `rewind`, `feof`,
`remove`, `rename`, `mkdir`, `chdir`, `opendir`/`readdir`/`closedir`, and
`uname`. Modes `"r"`, `"w"`, `"a"`, `"r+"`, `"w+"`, `"a+"` are supported by the
runtime; a few historical bugs are documented in that test.

In the emulator, files live in the active storage directory (the repository
`storage/` folder on Windows). Paths are relative to that directory. The
firmware supports at most `FIO_NUM_FILES` (8) open files.

Do not use POSIX file descriptors (`open`, `read`, `write`, `close`) unless you
have checked that the runtime maps them; the documented and tested interface is
stdio. `stdio.h` functions are the portable choice.

## Time, delays, and random numbers

The system timer runs at 100 Hz. `apiGetSysTimer16()` returns the low 16 bits;
the API's system timer function also exposes the full 32-bit value in
parameters 0..3. The starter's `neoGetTimer32()` reads both halves.

```c
apiDelay10ms(50);                 /* about 0.5 s */
uint16_t ticks = apiGetSysTimer16();
uint32_t frames = neoFrameCount(); /* v-blank counter, group 5 function 37 */
uint16_t r = apiRand16();
```

`neoFrameCount()` counts full screen redraws and is the best clock for
animation. The 100 Hz timer is better for fixed delays. Busy-waiting on
`neoGetTimer16()` is acceptable for short waits; `apiDelay10ms()` is simpler.

## Strings and formatting

cc65 `printf` supports the usual integer and string conversions, but:

- `int` is 16 bits; `long` is 32 bits. Use `%u`/`%d` for `int`, `%lu`/`%ld`
  for `long`, and cast explicitly.
- `%f` floating point is not available unless you link a floating-point
  printf variant; avoid floats in the small runtime.
- `%s` expects a NUL-terminated CPU string. The graphics API's length-prefixed
  strings are a different format; the starter's `neoDrawText()` converts.
- `printf` itself uses stack and code space. For tight game loops, prefer
  `putchar`/`cputs` or direct `neoWriteChar()`.

## What is not provided

- No `main(argc, argv)` command-line loader.
- No POSIX process, signal, or socket layer.
- No C interrupt dispatcher by default. Do not install IRQ handlers unless you
  also save/restore the cc65 runtime state and know the firmware's interrupt
  usage.
- No floating-point maths library in the starter link; add the appropriate
  cc65 library only if needed and check code size.
