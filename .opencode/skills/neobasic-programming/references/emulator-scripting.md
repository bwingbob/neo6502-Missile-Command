# Scripted emulator verification

Use a script for runtime claims instead of asking the user to click through the
emulator. The workflow below is adapted from the `neo6502-ozmoo` project's
`tools/test-neo6502-smoke.sh` and `tools/test-neo6502-save-restore.sh`, which
drive the SDL emulator, capture its window, and assert the rendered console.

## What transfers to NeoBasic

- The emulator reads loader arguments from the command line. Game/program input
  is **SDL keyboard input**, not stdin. Do not pipe input into the emulator.
- Wait for the window owned by the emulator PID, activate it explicitly, then
  inject text with `xdotool type` and keys with `xdotool key`.
- `path:DIR` sets the storage root. The default is `storage` relative to the
  current directory, so run from the project root or pass an absolute path.
- Loader arguments are processed left to right: `file@HEX` loads a raw binary,
  `run@HEX` sets the reset vector, `cold`/`warm`/`exec` set it to `$0800`/
  `$0803`/`$0806`, `trace` prints executed instructions, `keys` disables
  debugger keys, `scale=1`..`scale=4` sets display scale, and a `*.neo`
  argument loads a Neo container.
- Ozmoo launches raw interpreter binaries with `cold ...@1000 ... run@1000`.
  NeoBasic normally launches tokenised BASIC with `program.bas@page exec`.
  Do not copy the Ozmoo `run@1000` form into a BASIC workflow.
- Always terminate the emulator you started. Use an `EXIT` trap so failures and
  timeouts do not leave an SDL window running.

The Ozmoo scripts use an external firmware checkout for `emulator/neo` and
`firmware/common/include/interface/font_5x7.h`. This skill bundles a copy of
the font header in `assets/font_5x7.h`; the emulator binary is still external.

## Bundled helpers

| Path | Purpose |
|------|---------|
| `scripts/neo_emulator_smoke.sh` | Launch `.bas@page exec`, inject input, capture, decode, assert text |
| `scripts/decode_neo_console.py` | Decode screenshot pixels to a 53x30 text grid without OCR |
| `assets/font_5x7.h` | Firmware 5x7 font table used by the decoder |

Requirements: `python3` with Pillow, `xdotool`, ImageMagick `import`, an SDL
display, and a working Neo6502 emulator binary. If any are missing, say so
explicitly and do not claim the program was runtime-verified.

## Basic usage

From the project root, after the checker and tokeniser are clean:

```sh
python3 .opencode/skills/neobasic-programming/scripts/check_neobasic.py source.bsc
python3 /home/bob/Documents/neo6502/makebasic.zip source.bsc -oprogram.bas

.opencode/skills/neobasic-programming/scripts/neo_emulator_smoke.sh \
  program.bas \
  --expect "EXPECTED TEXT" \
  --workdir /tmp/opencode/neo-smoke
```

For programs that read keyboard input:

```sh
.opencode/skills/neobasic-programming/scripts/neo_emulator_smoke.sh \
  program.bas \
  --send "PLAYER ONE" \
  --expect "HELLO PLAYER ONE"
```

`--send TEXT` types TEXT and presses Return. `--key KEY` sends one xdotool key
name such as `Return` or `Escape`. `--storage DIR` passes `path:DIR` to the
emulator; use it when testing `open`, `exists()`, or save/restore behaviour.
Run `--help` for all options and environment-variable overrides.

## Screenshot decoding

The decoder samples the centre of each glyph cell and matches the pixels
against the firmware font, so it verifies rendered pixels rather than trusting
OCR. At the default `scale=3` the window is 1008x840. The 53x30 console grid
defaults are `X0=27`, `Y0=60`, `CW=18`, `CH=24`; override them only when the
scale or geometry changes.

The Ozmoo firmware console default is white on dark blue
(`255,241,232` / `29,43,83`). The local `/home/bob/Documents/neo6502/neo`
binary was observed with green on black (`0,238,51` / `0,0,0`), which the smoke
script uses as its default. Pass `--fg-rgb` / `--bg-rgb` when the observed
palette differs.

Known decoder limitation: `g` and `q` differ only in the font's eighth row,
which the decoder does not compare, so decoded `guit` can mean `quit`. Treat
that as a decoder artefact, not a program bug.

The decoder recovers text only. For sprites, tiles, or palette effects, keep
the screenshot and state explicitly that the visual result was not
automatically asserted.

## Manual recipe behind the script

Use this when the bundled script does not fit the situation:

```sh
EMU=/home/bob/Documents/neo6502/neo
WORK=/tmp/opencode/neo-smoke
mkdir -p "$WORK"

"$EMU" program.bas@page exec >"$WORK/emulator.log" 2>&1 &
EMU_PID=$!
trap 'kill "$EMU_PID" 2>/dev/null || true' EXIT

WINDOW_ID=""
until [[ -n "$WINDOW_ID" ]]; do
  WINDOW_ID="$(xdotool search --pid "$EMU_PID" 2>/dev/null | head -n 1 || true)"
  sleep 0.2
done
sleep 2

xdotool windowactivate --sync "$WINDOW_ID"
xdotool type --delay 60 -- "HELLO"
xdotool key Return
sleep 1

import -window "$WINDOW_ID" "$WORK/screen.png"
python3 .opencode/skills/neobasic-programming/scripts/decode_neo_console.py \
  --fg-rgb 0,238,51 --bg-rgb 0,0,0 \
  "$WORK/screen.png" \
  .opencode/skills/neobasic-programming/assets/font_5x7.h >"$WORK/decoded.txt"
grep -F "HELLO" "$WORK/decoded.txt"
```

## Debugging escalation

Use the least invasive mechanism that answers the question:

- Add `trace` to the loader arguments and capture stdout for a narrow
  instruction trace. It is very noisy.
- Debugger keys work unless `keys` was supplied: F6 breaks, F7 steps, F8 steps
  over, F9 sets a breakpoint, F2 homes the code view, F5 runs, Tab shows the
  game display, and Esc exits.
- A normal cold-booted BASIC session accepts `mon` to enter the WozMon-style
  monitor (`\` prompt); `N` returns to NeoBASIC. On clean exit the emulator
  writes a 64 KiB `memory.dump` in its working directory.
- Firmware System group 1, function 10 writes one debug character to emulator
  stderr. Keep temporary debug writes out of committed source.

## Verification rule

A scripted check is evidence only when the checker, tokeniser, and emulator
run all succeeded and the expected text was actually found. Record the output
directory and any palette or geometry overrides. If the runtime check could
not be performed, report that limitation instead of claiming success.
