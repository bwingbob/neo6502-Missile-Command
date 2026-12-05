# Firmware API and the typed wrappers

## The command block

The 6502 talks to the RP2040 firmware through eleven bytes at `$FF00`:

| Address | Name | Direction | Meaning |
|---------|------|-----------|---------|
| `$FF00` | command group | write | Writing a non-zero group starts a call. Cleared when accepted. |
| `$FF01` | function | write | Function number within the group. |
| `$FF02` | error | read/write | `DERROR`; usually 0 on success, non-zero on failure. Some calls return data here. |
| `$FF03` | hardware status | read | Firmware/hardware status byte; not used by the starter. |
| `$FF04-$FF0B` | parameters 0..7 | read/write | Eight bytes, interpreted per function. |

The order is: **set parameters, set function, write group last**. Writing the
group is the trigger. Use volatile accesses; an optimiser may otherwise cache a
result byte:

```c
#define NEO_CMD    (*(volatile uint8_t *)0xFF00)
#define NEO_FN     (*(volatile uint8_t *)0xFF01)
#define NEO_ERR    (*(volatile uint8_t *)0xFF02)
#define NEO_P(i)   (*(volatile uint8_t *)(0xFF04 + (i)))

NEO_P(0) = value;
NEO_FN = function;
NEO_CMD = group;
```

`NEO_CMD` is normally zero immediately after the write because the firmware
accepts the command and clears the latch. `neoWait()` spins until it is zero;
it waits for **acceptance**, not for asynchronous work such as a blitter DMA.

`NEO_ERR` is the shared error byte. A function may also use parameter 0 for its
result, and some read calls use parameters 0..3. Always consult the function's
documentation or firmware source before assuming which byte is the result.

## Group and function map

This is the subset relevant to C programs. The upstream `neo6502.h` already
defines groups 1, 2, 3, 4, 8; the starter defines the missing graphics, sprite,
controller, mouse, and blitter names.

### Group 1 — System

| Fn | Call | Parameters / result |
|----|------|---------------------|
| 0 | reset messaging | do not use routinely |
| 1 | timer | 32-bit 100 Hz count in P0..P3 |
| 2 | key status | P0 = USB HID key code; returns down state in P0, modifiers in P1 |
| 3 | BASIC | load/enter BASIC |
| 4 | credits | print contributors |
| 5 | serial status | serial data available |
| 6 | locale | P0/P1 two ASCII letters |
| 7 | system reset | full hardware reset |
| 8 | MOS | P0..P1 pointer to a `*` command string |
| 10 | debug write char | P0 character to UART/stderr |
| 11 | API version | P0 major, P1 minor, P2 patch |

### Group 2 — Console

| Fn | Call | Parameters / result |
|----|------|---------------------|
| 0 or 6 | write character | P0 character |
| 1 | read character | P0 = ASCII, or 0 if the queue is empty |
| 2 | console status | P0 = `$FF` if a key is available, else 0 |
| 3 | read line | edits the current line; length-prefixed result in P0..P1 |
| 4 | define hotkey | P0 = F1..F10 as 1..10; P2..P3 = string pointer |
| 5 | define character | P0 = 192..255; P1..P7 rows |
| 7 | set cursor | P0 = x, P1 = y (character cells) |
| 9 | screen size | P0 = **width**, P1 = **height** (firmware; listing is reversed) |
| 12 | clear screen | none |
| 13 | get cursor | P0 = x, P1 = y |
| 14 | clear region | P0/P1 = start x,y; P2/P3 = end x,y |
| 15 | set text colour | P0 = ink, P1 = paper |
| 16 | inverse cursor | toggles |
| 18 | get text colour | P0 = ink, P1 = paper |
| 19 | show/hide cursor | P0 non-zero = visible |

### Group 3 — File I/O

The C stdio layer in `none.lib` uses these calls. Use `fopen`/`fread`/`fwrite`
rather than calling them directly. They cover open, close, seek, tell, read,
write, size, set size, rename, delete, mkdir, chdir, stat, directory open/read/
close, copy, and attributes. Error codes are `FIOERROR_*` in `neo6502.h`.

### Group 4 — Mathematics

| Fn | Call | Parameters |
|----|------|------------|
| 28 | random integer | Uses maths Register 1, not the `$FF00` parameters: returns 0..n-1. Use `apiRand16()` instead of calling this directly. |

Group 4 is a register-based maths coprocessor, not a parameter-block API. The
starter does not expose it; use `apiRand16()` (and the cc65 maths library) for
ordinary C code.

### Group 5 — Graphics

| Fn | Call | Parameters |
|----|------|------------|
| 1 | set defaults | P0 AND, P1 XOR, P2 solid, P3 size, P4 flip |
| 2 | line | P0/P1 x0,y0, P2/P3 x1,y1 (signed 16-bit pairs) |
| 3 | rectangle | P0/P1 corner, P2/P3 opposite corner |
| 4 | ellipse | P0/P1 corner, P2/P3 opposite corner |
| 5 | pixel | P0/P1 x,y |
| 6 | text | P0/P1 x,y; P4/P5 pointer to length-prefixed string |
| 7 | image | P0/P1 x,y; P4 image ID |
| 8 | tilemap | top-left x in P0/P1, y in P2/P3; bottom-right x in P4/P5, y in P6/P7 |
| 32 | set palette | P0 index, P1 red, P2 green, P3 blue |
| 33 | read pixel | P0/P1 x,y; result in P0 |
| 34 | reset palette | none |
| 35 | set tilemap | P0/P1 map address, P2/P3 x, P4/P5 y |
| 36 | read sprite pixel | P0/P1 x,y; result in P0 |
| 37 | frame count | 32-bit v-blank count in P0..P3 |
| 38 | get palette | P0 index; P1/P2/P3 RGB |
| 39 | write pixel | P0/P1 x,y; P4 colour |
| 64 | set colour | P0 colour |
| 65 | set solid | P0 flag |
| 66 | set draw size | P0 scale |
| 67 | set flip | P0 bits: bit 0 horizontal, bit 1 vertical |

### Group 6 — Sprites

| Fn | Call | Parameters |
|----|------|------------|
| 1 | reset all | none |
| 2 | set/update | P0 ID, P1/P2 x, P3/P4 y, P5 image, P6 flip, P7 anchor |
| 3 | hide | P0 ID |
| 4 | collision | P0/P1 IDs, P2 distance; result in P0 |
| 5 | position | P0 ID; x in P1/P2, y in P3/P4 |

Image bit 6 selects 32x32. `$80`/`$8080` means "no change" for the relevant
field. The parameter block ends at P7: the "flags" byte mentioned in the API
listing has no parameter slot, and `SPRUpdate` never reads it; the listing's
"bit 0 of flags selects 32x32" is stale.

### Group 7 — Controller

| Fn | Call | Parameters |
|----|------|------------|
| 1 | read default | P0 = combined keyboard + all pads |
| 2 | controller count | P0 = number of physical pads (not keyboard) |
| 3 | read controller | P0 = index (0 keyboard, 1+ physical); 32-bit bits in P0..P3 |

### Group 8 — Sound

| Fn | Call | Parameters |
|----|------|------------|
| 1 | reset all | none |
| 2 | reset channel | P0 channel |
| 3 | startup beep | none |
| 4 | queue sound | P0 channel, P1/P2 frequency, P3/P4 duration, P5/P6 slide, P7 source |
| 5 | play effect | P0 channel, P1 effect |
| 6 | channel status | P0 channel; P0 = queued note count |
| 7 | queue extended | as 4 plus P7 type, P8 volume. `P8` is `$FF0C`, one byte past the nominal parameter block; the firmware reads `DCOMMAND[12]` directly. **Verified non-functional on the tested emulator build**: silently ignored (no queue entry, no DERROR). Prefer fn 4. The starter's `neoQueueSoundEx` wraps it with this caveat. |
| 8 | channel count | P0 = number of channels |

### Group 11 — Mouse

| Fn | Call | Parameters |
|----|------|------------|
| 1 | move cursor | P0/P1 x, P2/P3 y |
| 2 | show/hide | P0 non-zero = visible |
| 3 | get state | x P0/P1, y P2/P3, buttons P4, wheel P5 |
| 4 | present | P0 = non-zero if a mouse is attached |
| 5 | select cursor | P0 cursor index |

Buttons: bit 0 = button 1, bit 1 = button 2, etc., set when pressed.

### Group 12 — Blitter

| Fn | Call | Parameters |
|----|------|------------|
| 1 | busy | P0 non-zero while a transfer is active |
| 2 | simple copy | P0 from page, P1/P2 from address, P3 to page, P4/P5 to address, P6/P7 count |
| 3 | complex copy | P0 action, P1/P2 source descriptor, P3/P4 target descriptor |
| 4 | blit image | P0 action, P1/P2 source, P3/P4 x, P5/P6 y, P7 destination format |

Page bytes: `$00` = 6502 RAM, `$80`/`$81` = video RAM, `$90` = graphics RAM.
Actions: `0` copy, `1` copy masked (transparent value), `2` solid masked.
Formats: `0` bytes, `1` nibble pairs, `2` bits, `3` high nibble, `4` low nibble
(source and target restrictions apply; see `references/graphics.md`).

## Passing pointers and strings

Two different string formats appear in the API:

- **NUL-terminated C string**: `neoDrawText()` takes a `const char *` and
  converts it to the firmware format internally.
- **Length-prefixed string** (`uint8_t length` followed by bytes): graphics
  text (function 5,6), hotkey definitions, and other firmware calls. The
  starter's `neoDrawText()` builds a static buffer with `buffer[0] = length`
  and passes its address in P4/P5.

Pointers are 16-bit little-endian values written into two consecutive
parameter bytes. `NEO_SET16(i, value)` does this. Parameter pairs are aligned
as documented per function; they are not always P0/P1. For example, sprite set
uses P1/P2 for x and P3/P4 for y because P0 is the sprite ID.

## Adding a new wrapper

Follow the existing pattern:

```c
uint8_t __fastcall__ neoExample(uint8_t a, uint16_t b)
{
    NEO_SET8(0, a);
    NEO_SET16(1, b);
    NEO_CALL(API_GROUP_EXAMPLE, API_FN_EXAMPLE);
    return NEO_GET8(0);
}
```

Rules:

1. Check the firmware `.inc` dispatcher and the C/C++ implementation, not only
   the API listing.
2. Write all parameters **before** `NEO_CALL`.
3. Put the return value in the documented byte; do not assume P0 unless the
   source says so.
4. If the call starts DMA or another asynchronous operation, do not read the
   destination until `neoBlitterBusy()` reports idle.
5. Add the constants under `#ifndef` in `neo6502_api.h` so future upstream
   headers can override them without duplicate-definition errors.
6. Mark the wrapper UNVERIFIED until you have run it in the emulator.

## Upstream helper aliases

`neo6502apilib.h` defines convenience aliases; both spellings work:

```c
KeyWait()            == apiKeyWait()
GetInkPaperColour()  == apiGetInkPaperColour()
SetTextColour()      == apiSetInkPaperColour()
SetCursorPos()       == apiSetCursorPos()
PlaySoundEffect()    == apiPlaySoundEffect()
HideCursor()         == apiHideCursor()
ShowCursor()         == apiShowCursor()
```

Avoid the `API_FN_SYSTEM RESET` macro in the upstream header: it is a typo that
does not expand to a usable function number. Use group 1 function 7 directly if
you ever need a system reset.

## Error handling

Most calls set `$FF02` (DERROR) to 0 on success. Read it immediately after the
call, before another API call overwrites it. The starter checks it after the
key wait:

```c
if (NEO_ERR != 0) {
    printf("last API call failed: %u\n", (unsigned)NEO_ERR);
}
```

Some read functions put their result in P0 and leave DERROR untouched. Do not
treat a non-zero result byte as an error unless the function documents it that
way. For example:

- `neoReadChar()` uses P0 for the character; 0 means "no key".
- `neoConsoleStatus()` uses P0 for availability.
- `neoReadPixel()` uses P0 for the colour.
- `neoGetScreenSize()` uses P0/P1 for width/height.
- `neoSpriteCollision()` uses P0 for the boolean result.

`neoWait()` has no timeout. If the firmware never clears the command byte, the
program hangs. That only happens if the API is called before the firmware is
ready or with an invalid command; avoid calling the API from a reset handler.
