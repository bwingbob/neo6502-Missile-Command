# NeoBasic console, files, and hardware I/O

## Console output and input

- `print <stuff>` prints strings and numbers. Separators: `,` advances to the
  next print zone; `;` prints with no spacing. A trailing `;` suppresses the
  newline. `spc(n)` and `tab(n)` help with layout.
- `input <stuff>` uses the same syntax as `print` but reads variables from the
  keyboard.
- `cursor x,y` sets the text position; `cls` clears the graphics screen to the
  current background colour (it does **not** clear sprites).
- `ink fgr[,bgr]` sets console foreground and optional background colour.
  Colours are palette indexes 0-15 (see `graphics-sound.md`).
- `defchr ch,...` defines UDG character ch (192-255) from 7 rows of 0-63.
- `locale "de"` selects a two-character locale.
- `edit` starts the screen editor (left/right/home/end/backspace/delete,
  enter, up/down/page up/page down; Esc exits; Ctrl+P/Ctrl+Q insert/delete a
  line). It edits the program's line numbers directly and renumbers from 1,
  so avoid it for programs relying on line numbers.
- `fkey` lists function-key definitions; `fkey key,string$` defines F1-F10.

## Files

Upstream example (`examples/basic/examples/fileio.bsc`):

```basic
open output 4,"test.file"
print #4,42,"Hello"
close 4

open input 5,"test.file"
input #5,n,test$
close 5

print n,test$
print exists("test.file")
print exists("made.up.file")
```

- `open input|output [channel],[file]` — `output` erases an existing file.
  Opening a missing input file errors; check `exists(file$)` first rather than
  trapping it.
- `close [handle]` closes one file, or all files if omitted.
- Binary typed format: `print #ch,expr,...` and `input #ch,var,...`.
  On disk a string is `<length><bytes>`; a number is `$ff <type> <4 bytes>`.
- ASCII line format: `print line #ch,a$,b$` and `input line #ch,a$`.
  All variables must be strings; lines are LF-separated (byte 10), control
  characters below 32 are skipped except TAB (9) which becomes a space.
  The docs write `#channel.var` but the implementation requires commas after
  the channel and between variables — prefer `print line #4,a$,b$`.
- Binary and line formats are **not** interchangeable.
- `eof(f)` returns nonzero at end of file.
- The emulator has no real SD/USB key: it uses a `storage/` directory in the
  working directory. Use `path:<path>` on the emulator command line to change
  it.

Other storage commands:

- `load "file"[,address]` loads to BASIC space or a specific address.
- `save "file"[,addr,size]` saves a BASIC program or a memory range
  (used by inline-assembler examples to persist generated code).
- `gload "file"` loads a graphics object file into graphics memory.
- `cat [pattern]` lists files; `cat "ac"` shows names containing `ac`.
- `delete` deletes a line or range of lines; `new` erases the program;
  `old` undoes a `new` (may fail after heavy editing); `run` runs it;
  `run "program"` loads and runs a file.

## Keyboard and mouse in a game loop

```basic
'   Keyboard (non-blocking)
repeat
    k$ = inkey$()
    if k$ <> "" then print "Key ";k$
    wait 2
until false

'   Mouse
mouse show
mouse to 260,180
repeat
    b = mouse(x,y,s)
    print chr$(20);x;" ";y;" ";b;" ";s;" "
until false
```

`mouse hide` hides the pointer; `mouse cursor n` selects a cursor shape (0 is
the default hand pointer). `key(n)` reads USB HID scancodes, useful for
held-key movement. `wait cs` waits cs hundredths of a second; for finer or
non-blocking timing use `time()` or `event()`.

## Joypads

```basic
btn = joypad(dx,dy)
if btn & 1 then newSize = 40   ' A
if btn & 2 then newSize = 10   ' B
x = x + dx*8:y = y + dy*8

count = joycount()
btn = joypad(1,dx,dy)          ' specific pad; 0 = keyboard emulation
```

If no pad is attached, WASD plus cursor keys emulate direction and O/P (or
Z/X in older examples) emulate buttons; verify current mappings against the
firmware source before documenting them for users.

## Events and timing

`event(v,r)` takes an integer timer variable and a rate in hundredths of a
second. It returns `-1` at that rate. `v=0` resets/restarts the timer, `v=-1`
freezes it (set back to 0 to resynchronise). See `functions.md` for examples.

## Serial, I2C, and SPI (UEXT)

All of these take comma-separated data, which may be numbers or strings. A
semicolon after a constant (`4137;`) sends it as a 16-bit value.

| Command | Purpose |
|---------|---------|
| `uconfig baud[,protocol]` | Configure UART; only 8N1 currently supported |
| `usend device,data` / `utransmit d,a,s` / `ureceive d,a,s` | UART send/transmit/receive bytes from address a, count s |
| `isend device,data` / `itransmit d,a,s` / `ireceive d,a,s` | I2C equivalents |
| `iwrite dev,reg,b` | Write a byte to an I2C register |
| `ssend data` / `stransmit a,s` / `sreceive a,s` | SPI equivalents |
| `pin pin,value` / `pin pin input|output` | Set or configure a UEXT pin |
| `analog(n)` / `pin(n)` | Read analogue level / digital pin (functions) |

## Firmware commands from BASIC

- `mos <command>` executes a MOS command; `result = mos(<command>)` returns a
  nonzero error code instead of raising a BASIC error.
- For direct register-level access use `poke`/`doke` on the API parameter
  area (`$ff00` command, `$ff01` function, `$ff02` error, `$ff03` status,
  `$ff04-$ff09` parameters) and the vectors in `$ff10-$fff9`. Upstream mouse
  cursor example:

```basic
poke $ff04,1:call send.message(11,2)
doke $ff04,128:doke $ff06,64:call send.message(11,1)
```

Prefer a documented BASIC wrapper or `mos()` when one exists; see
`interop.md` for addresses and the firmware API conventions.
