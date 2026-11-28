# NeoBasic built-in functions

Grouped by purpose. Names are case-insensitive. `$` suffix marks string
results; optional arguments are shown in `[brackets]`. See `language.md` for
operators and statements, `io-hardware.md` for input/device details.

## Arithmetic and trigonometry

| Function | Meaning |
|----------|---------|
| `sin(n)` `cos(n)` `tan(n)` | Trigonometry; **n is in degrees** |
| `atan(n)` `atan2(y,x)` | Arctangent in degrees; `atan2` from `dy`/`dx` |
| `sqr(n)` | Square root |
| `exp(n)` | e to the power n |
| `log(n)` | Natural logarithm |
| `pow(a,b)` | a to the power b; always returns floating point |
| `int(n)` | Whole part of a float; integers unchanged |
| `min(a,b)` `max(a,b)` | Smaller/larger of two numbers **or strings** |
| `rand(n)` | Random integer `0 <= x < n` |
| `rnd(n)` | Random float `0 <= x < 1`; n is ignored |
| `true` / `false` | `-1` / `0`, for readable conditions |

## Strings

| Function | Meaning |
|----------|---------|
| `asc(s$)` | ASCII of first character, 0 for empty string |
| `chr$(n)` | One-character string from ASCII code |
| `str$(n)` | Number to string |
| `val(s$)` | String to number; errors on a bad number |
| `isval(s$)` | `-1` if `s$` converts cleanly, else `0` — use before `val` |
| `len(a$)` | Length in characters |
| `left$(a$,n)` `right$(a$,n)` | First / last n characters |
| `mid$(a$,f[,s])` | Characters from 1-based position f; s defaults to rest |
| `instr(str$,search$)` | First 1-based position, 0 if not found |
| `upper$(a$)` `lower$(a$)` | Case conversion |
| `spc(n)` | String of n spaces |
| `tab(n)` | Advance the print cursor to column n if not already past it |

## Memory and system

| Function | Meaning |
|----------|---------|
| `alloc(n)` | Allocate n bytes, return starting address |
| `peek(a)` | Read a byte at address a |
| `deek(a)` | Read a 16-bit word at address a |
| `page` | Address of the program base / variable table |
| `himem` | First byte after the end of BASIC's memory use |
| `time()` | Hundredths of a second since power-on |
| `vblanks()` | Vblank count since power-on (updated at vblank start) |
| `mos(command)` | Firmware command; returns nonzero error code |
| `err` `erl` | Current error number and error line number |
| `locale a$` | Statement: set a two-character locale, e.g. `locale "de"` |
| `exists(file$)` | `-1` if the file exists, else `0` |
| `eof(f)` | Nonzero at end of file f |

## Keyboard, pointer, and timing input

| Function | Meaning |
|----------|---------|
| `inkey$()` | Next keystroke from the buffer, or `""` |
| `key(n)` | State of USB HID scancode n |
| `joycount()` | Number of attached joypads (excludes keyboard emulation) |
| `joypad([index,]dx,dy)` | Button bits; `dx`/`dy` receive `-1/0/1`. Index 0 is keyboard emulation; omit index for a composite |
| `havemouse()` | Nonzero if a mouse is attached |
| `mouse(x,y[,scroll])` | Button bits (bit 0 left, bit 1 right); writes x, y, wheel scroll |
| `event(v,r)` | Fires `-1` every r/100 s using integer variable v as timer. `v=0` resets, `v=-1` freezes |
| `analog(n)` | Voltage on pin n, 0..4095 |
| `pin(n)` | UEXT pin level; output latch value if configured as output |
| `idevice(device)` | Nonzero if an I2C device responds |
| `iread(device,register)` | Byte from an I2C device register |
| `uhasdata()` | True when the UART receive buffer has data |

Joypad button bits: bit 0 = A, bit 1 = B, bit 2 = X, bit 3 = Y (confirmed by
the current firmware source comment). Keyboard-emulation mappings differ
between docs and firmware versions — check the current firmware if the exact
keys matter.

## Graphics and sound helpers

| Function | Meaning |
|----------|---------|
| `point(x,y)` | Screen pixel colour index (graphics layer only) |
| `spoint(x,y)` | Colour index on the sprite layer; 0 is transparent |
| `spritex(n)` `spritey(n)` | Sprite n's drawn centre coordinates |
| `hit(s1,s2,distance)` | True when centres are within `distance` pixels |
| `notes(c)` | Notes outstanding on sound channel c, including the current one |

## Examples

```basic
'   Non-blocking key polling with a one-second timeout
deadline = time() + 100
repeat
    k$ = inkey$()
until k$ <> "" or time() > deadline

'   Safe numeric conversion line
s$ = "42"
if isval(s$) then n = val(s$) else n = 0: endif

'   Timed events without WAIT
tDot = 0:tStar = 0
repeat
    if event(tDot,7) then print ".";
    if event(tStar,100) then print "*";
until false
```

For drawing, sprites, and sound commands (as opposed to these helper
functions), see `graphics-sound.md`.
