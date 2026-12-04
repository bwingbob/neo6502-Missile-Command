---
name: Neo6502 C Programming (cc65)
description: >
  Write, build, run, and debug C programs for the Neo6502 with the cc65
  toolchain and PeteGollan's none.lib/api.lib runtime. Use for cc65 setup,
  linker configuration, .nee/.neo packaging, firmware API calls, graphics,
  sprites, controller, mouse, sound, blitter, file I/O, and BASIC-to-C ports.
  For NeoBasic work use neobasic-programming.
---

# Neo6502 C Programming (cc65)

The Neo6502 is a 65C02 with 64K flat RAM, a 320x240 256-colour display, up to
128 sprites, sound, USB keyboard/mouse/joypad, and a memory-mapped firmware API
at `$FF00`. It is **not** an official cc65 target, so C programs are built with
`-t none` plus a Neo6502-specific `crt0.o`, `none.lib`, linker config, and
`api.lib`.

This skill uses PeteGollan's `Neo6502-programs` runtime as the build base and
the official `paulscottrobson/neo6502-firmware` source as the specification for
API behaviour. The firmware repo is reference documentation, not a linkable
SDK.

## Routing

Read the smallest useful set of references before writing code:

| Task | Reference |
|------|-----------|
| Install cc65, fetch the runtime, build/link/package, command-line flags | `references/toolchain.md` |
| `crt0`, memory map, stack, `.nee` vs `.neo`, console and file I/O, timing | `references/runtime.md` |
| `$FF00` command block, groups/functions, parameter passing, upstream `api.lib` helpers, wrapper inventory | `references/api.md` |
| Graphics layer, palette, text/images, sprites, anchors, mouse, blitter, controller, sound | `references/graphics.md` |
| Porting NeoBasic code (including `missile_command.bsc`) to C | `references/porting-basic.md` |
| Build assertions, scripted emulator runs, screenshot decoding, keyboard injection | `references/testing.md` |
| cc65/API traps, stale documentation, things not to trust | `references/pitfalls.md` |
| Upstream URLs, commits, file locations, and what was verified against which source | `references/sources.md` |
| Fetch/update the runtime | `scripts/setup-upstream.sh`, `scripts/setup-upstream.ps1` |
| Scripted Linux/X11 runtime check (UNVERIFIED here) | `scripts/neo_c_smoke.sh` |
| Scripted Windows runtime check (VERIFIED here) | `scripts/neo_c_smoke.ps1` |
| Starting a new program | `templates/starter/` |

All paths are relative to this skill directory. When documentation and firmware
source disagree, follow the firmware source and confirm with an emulator run.

## Golden rules

1. **Build against the cc65 runtime, not the firmware repo.** Use
   `crt0.o`/`none.lib`, `api.lib`, and `neo6502.cfg` from
   `PeteGollan/Neo6502-programs` (see `references/toolchain.md`). Do not try to
   link the firmware's RP2040 sources or an old `examples/c` zip.
2. **Keep `-t none` and the Neo6502 linker config.** The config places code at
   `$0800`, defines the 1 KB stack, and supplies the constructor tables cc65
   expects. A stock `none` runtime may link but will not provide the Neo6502
   console/file drivers or the same return-to-NeoBASIC behaviour.
3. **Package before running.** `main.nee` is the linked binary; `exec.zip`
   produces `main.neo` with load and exec addresses. Run `neo main.neo`, never
   `neo main.nee` and never `neo main.neo@800 cold` (that skips the header).
4. **Treat the API block as volatile memory.** Set the parameters and function,
   then write the command group last. Use `volatile uint8_t *` accessors; do not
   assume the compiler will not cache a read.
5. **Know which layer you are drawing on.** Printing console text writes both
   foreground and background pixels into the graphics memory. `neoCls()` clears
   both (and resets graphics defaults) but not sprites; `PAPER_BLACK_TRANSP`
   (`0x90`) is masked to palette index 0 (black), so it paints black rather than
   preserving graphics under the glyph cell. Draw graphics after console text.
6. **Graphics text uses pixel coordinates.** Despite the API listing saying
   "character cell", `GFXScaledText` advances 6 pixels per glyph (times draw
   size). Sprites use screen pixel coordinates and separate image IDs.
7. **Sprites: image bit 6 selects 32x32.** `image = id | NEO_SPRITE_32`.
   The API listing's "bit 0 of flags" is stale; `SPRUpdate` reads only P0..P7
   and sizes from the image byte. Values `$80` (image/flip/anchor) and
   `$8080` (X/Y) mean "do not change".
8. **Do not busy-wait on `$FF00` for DMA.** The command byte clears when the
   firmware accepts a call. Blitter completion is a separate poll
   (`neoBlitterBusy()`); see `references/graphics.md`.
9. **Keyboard input has two APIs.** `neoReadChar()` returns ASCII from the
   console queue. `neoKeyStatus(HID code)` tests a physical key and is the one
   for games. Controller bits are `Y X B A Down Up Right Left`, high to low.
10. **Verify by compiling and running.** A clean compiler run is necessary but
    not sufficient: the starter's API wrappers compile, but several
    sprite/blitter/mouse wrappers have not been exercised at runtime. Mark
    unverified behaviour instead of presenting it as tested.

## Quick start

Prerequisites: cc65 (`cl65`), git, Python 3, `exec.zip`, and the emulator.
See `references/toolchain.md` for install commands.

```sh
# 1. Fetch the cc65 runtime (default: <skill>/vendor/Neo6502-programs)
.opencode/skills/neo6502-c-programming/scripts/setup-upstream.sh

# 2. Build and package the starter
cd .opencode/skills/neo6502-c-programming/templates/starter
NEO_C_ROOT=../../vendor/Neo6502-programs ./build.sh

# 3. Run the packaged executable
/path/to/neo main.neo
```

The equivalent Windows build is `.\build.ps1`, and the scripted runtime check is:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -Command "& '.opencode\skills\neo6502-c-programming\scripts\neo_c_smoke.ps1' '.opencode\skills\neo6502-c-programming\templates\starter\main.neo' -Expect 'Neo6502 C starter','Firmware API: 1.0.0','Console: 53x30'"
```

## Workflow

1. **Classify the task**: new program, feature, port from BASIC, API wrapper,
   build/tooling fix, or runtime investigation.
2. **Read the relevant reference(s)** from the routing table, then inspect any
   existing C sources and the upstream example that matches the task.
3. **Write small, typed wrappers** around the API instead of scattering magic
   `$FF00` writes. Keep `uint8_t`/`uint16_t` parameters and little-endian
   packing explicit.
4. **Build** with `build.sh` (Linux/WSL) or `build.ps1` (Windows). Fix every
   compiler and linker warning you introduce; keep the generated `.map` for
   memory questions.
5. **Run** `app.neo` in a fresh emulator. For text claims use
   `scripts/neo_c_smoke.ps1` (Windows) or `scripts/neo_c_smoke.sh` (Linux, X11)
   rather than reading a screenshot by eye.
6. **Check hardware state**, not just output: graphics pixels, sprite positions,
   controller bits, file contents, and return-to-BASIC on exit.
7. **Mark unverified wrappers.** The starter's console/system calls and the
   rectangle/line/text graphics path have been run; sprite, mouse, sound,
   palette, pixel, image and blitter wrappers have only been compiled. Say so.
8. **Summarise** changed files, exact build/run commands, observed output, and
   any remaining uncertainty. Do not commit or push unless asked.

## Verification checklist

Before reporting a C change as working:

- [ ] `build.sh`/`build.ps1` completes with exit code 0.
- [ ] `main.neo` exists and is newer than the source; `main.map` shows
      `STARTUP`/`CODE` in RAM at `$0800` and a stack of `$0400`.
- [ ] A fresh emulator starts the program with `neo app.neo` (no `@800 cold`).
- [ ] Expected console text decodes from a screenshot, or the program visibly
      runs; use `neo_c_smoke.ps1`/`.sh` where possible.
- [ ] The program exits back to NeoBASIC when designed to; otherwise it is
      intentionally resident.
- [ ] Any file I/O used the emulator's `storage/` directory.
- [ ] New or changed API calls match firmware source, not just an API listing.
- [ ] Every wrapper not exercised at runtime is labelled UNVERIFIED.

## Unverified in this skill

The starter was compiled with cc65 V2.19 and run in the Windows emulator:
system version/timer, console I/O and colours, graphics defaults/colour/rect/
line/text, controller read, key wait, and return to BASIC.

A dedicated wrapper harness (`c/wraptest.c` in the missile_command project)
later verified at runtime: the `$FFFF` graphics-bank load, image draw via
function 7 with pixel readback, sprite set/position/hide/collision, mouse
present/state plus injected move and click, arrow-key status, simple and
complex blitter copies with busy polls, and stdio file round trips. See
`references/sources.md` for the full evidence record.

Still compile-only: palette calls, pixel write, ellipse, sprite reset, mouse
move/show, all sound calls, blit image (function 4), frame count, controller
count/per-index read, and the system timer wrappers.
