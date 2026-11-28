# NeoBasic toolchain and verification

## File types

| Extension | Meaning |
|-----------|---------|
| `.bsc` | BASIC source text (line numbers optional) |
| `.bas` | Tokenised BASIC program |
| `.gfx` | Graphics objects: tiles and sprites |
| `.neo` | Packaged, optionally autorunning executable |

Extensions are conventions, not mandatory. The firmware release also ships
`makebasic.zip`, `exec.zip`, `nxmit.zip`, `listbasic.zip`, `makeimg.zip`,
`createblanks.zip`, and the `neo` emulator (`.exe` on Windows). The `.zip`
files are Python zipapps and need Python 3 (image tools also need Pillow).

## Tokenising with makebasic

```sh
python3 makebasic.zip source.bsc -oprogram.bas
```

The `-o` argument is written as one word: `-oprogram.bas`. Windows uses
`python` instead of `python3`. Line numbers are optional; auto-numbering
starts at 100 in steps of 10 unless a line begins with a number. Source can
use `'` and `//` comments plus `#define`, `#library`, `#nolibrary` directives
(see `language.md`).

### Strict pre-tokenisation check

`makebasic.zip` is permissive: apostrophe comments become comment tokens, and
statement words absent from its token table can be added as identifiers rather
than rejected. Run the bundled checker before tokenising:

```sh
python3 scripts/check_neobasic.py source.bsc
```

It loads the authoritative token table from `makebasic.zip`, flags banned
Visual Basic/QBASIC/BBC forms and bare `proc`/`call`, and reports statement
words or function calls not present in the token table. Treat every finding as
an error. The checker reuses `scripts/strip_basic_comments.py`, a comment
preprocessor from the Midway Neo6502 project.

To build a library and main program together:

```sh
python3 makebasic.zip mylib.bsc library mainprogram.bsc -oprogram.bas
```

Detokenise or list with `listbasic.zip program.bas >program.listed.bsc`.
The screen editor (`edit` inside BASIC) renumbers programs from 1 upward and
is not suitable as a source editor for line-number-dependent programs.

## Running in the emulator

```sh
../bin/neo program.bas@page exec
..\bin\neo.exe program.bas@page exec   # Windows
```

Loader suffixes:

| Suffix | Meaning |
|--------|---------|
| `@page` | Load tokenised BASIC into the page where BASIC expects it |
| `@ffff` | Load into graphics object memory |
| `@<hex>` | Load arbitrary binary at that address |
| `path:<path>` | Set the emulator's storage path |

Boot modes / reset vectors:

| Argument | Meaning |
|----------|---------|
| `cold` | Cold start at `$800`, avoids the monitor |
| `warm` | Warm start at `$803`, retains memory |
| `exec` | Run the loaded BASIC at `$806` (warm entry to the program) |
| `run@<hex>` | Arbitrary start address (`run@803` equals `warm`) |
| `keys` | Disable built-in debugger keys; then Ctrl+Esc exits the emulator |

`cold`, `warm`, and `exec` only choose the reset vector before reset; start a
fresh emulator process when you need genuinely clean RAM. Later arguments win
if more than one is supplied.

The emulator simulates USB/SD storage with a `storage/` directory in the
working directory. Put `.bas`, `.gfx`, and data files there for `cat`, `open`,
`load`, `gload`, etc. The debugger can be entered with opcode `$03`; keys
include F1 reset, F2 home, F5 run, F6 break in, F7 step, F8 step over,
F9 breakpoint, Tab show display, and Esc exit. `keys` disables these keys and
requires Ctrl+Esc to exit.

On real hardware a file named `autostart.bas` in the storage root runs at
boot; holding A skips it.

For scripted keyboard input, screenshot capture, and console assertions, see
`emulator-scripting.md` and `scripts/neo_emulator_smoke.sh`. Do not pipe
program input to emulator stdin; the SDL window needs `xdotool`.

## Packaging a .neo executable

Header magic is `03 4e 45 4f` (`$03` + `"NEO"`), then minimum firmware version,
execution address, and repeated load blocks with control/load/size/comment/
data fields. Build and inspect with:

```sh
python3 exec.zip program.bas@page graphics.gfx@ffff exec -oprogram.neo
python3 exec.zip -dprogram.neo
```

Commands accepted by `exec.zip`:

- `<file>@page` — tokenised BASIC
- `<file>@ffff` — graphics objects
- `<file>@<hex>` — arbitrary binary
- `run@<hex>` — explicit execution address
- `exec` — set execution address to `$806` (run BASIC)

At runtime, `LoadExtended` handles autorun. If loading blocks yourself,
remember the code performing the load can be overwritten by the loaded data.

## Serial upload to real hardware

```sh
python3 nxmit.zip /dev/ttyUSB0 b:program.bas g:graphics.gfx k:RUN!
```

- `b:<file>` — tokenised BASIC (must already be `.bas`)
- `g:<file>` — graphics memory
- `f:<file>@<hex>` — CPU memory at a specific address
- `k:<text>` — inject keystrokes (`!` means RETURN)
- `s:<file>` — copy a file into target storage

Put the board into upload mode first (e.g. type `/` then RETURN at the BASIC
prompt). Port is `COM1` on Windows or `/dev/ttyUSB0` on Linux. Current
`nxmit.py` and the firmware common header use 230400 baud; the serial wiki
still quotes 460 kbps. Try 230400 first and check your release if a transfer
fails.

## A full crossdev build (upstream pattern)

```sh
BINDIR=..
python3 $BINDIR/makeimg.zip                 # tile_16.png etc -> graphics.gfx
cp graphics.gfx storage
python3 $BINDIR/makebasic.zip source.bsc -oprogram.bas
$BINDIR/neo program.bas@page exec
```

## Verification checklist

- [ ] `makebasic.zip` tokenises without errors and produces the expected
      `.bas` path.
- [ ] Program starts in a fresh emulator with `file@page exec`, not only
      after `warm`.
- [ ] Text-output or input-flow claims are backed by a scripted emulator run
      that found the expected strings, or the missing tooling is reported.
- [ ] All code paths exercised: procedures, loops, `DATA`/`READ`, error paths.
- [ ] Graphics objects loaded (`gload` or `@ffff`) and image indexes are in
      range for their object type.
- [ ] Sprites explicitly cleared with `sprite clear` when restarting a level.
- [ ] File I/O tested against the emulator `storage/` directory; `exists()`
      guards input files; binary and line formats are not mixed.
- [ ] Machine-code interop passes the two-pass rule and does not persist state
      in BASIC's zero page `$10-$41`.
- [ ] `.neo` package dumps cleanly with `exec.zip -d` and autoruns.
- [ ] Unverified upstream claims (sound duration units, `PRINT LINE`
      separators, joypad keyboard mapping, exact `ON ERROR` recovery) are
      either tested or flagged to the user. `nxmit` baud is 230400 in current
      source.

## Canonical sources

- Firmware repo: https://github.com/paulscottrobson/neo6502-firmware
- Examples: `examples/basic/examples/`, `examples/basic/games/`,
  `examples/basic/demos/`, `examples/basic/hardware/`,
  `examples/basic/testing/`, `basic/libraries/`
- Tokeniser/exec scripts: `basic/scripts/`, upload script: `firmware/scripts/`
- Docs: https://neo6502.com/reference/basic/ ,
  https://neo6502.com/reference/formats/ ,
  https://neo6502.com/reference/graphics/ ,
  https://neo6502.com/reference/memory/ ,
  https://github.com/paulscottrobson/neo6502-firmware/wiki/Cross-Development ,
  https://github.com/paulscottrobson/neo6502-firmware/wiki/Emulator-usage ,
  https://github.com/paulscottrobson/neo6502-firmware/wiki/Serial-Interface
