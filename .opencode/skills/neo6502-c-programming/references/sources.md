# Sources, versions, and what was verified against what

This skill combines two upstream projects with opposite roles:

| Project | Role |
|---------|------|
| `PeteGollan/Neo6502-programs` | Build/runtime base: `crt0.o`, `none.lib`, `api.lib`, headers, linker config, examples |
| `paulscottrobson/neo6502-firmware` | Specification: what each API group/function actually does |

The firmware is an RP2040 program. It is **not** linked into a 6502 C program.

## Pinned versions used to build the skill

### Runtime

```text
https://github.com/PeteGollan/Neo6502-programs
commit 3c7c1ea75929ef5753fe1a75e1fd5f7448657db4
date   2025-09-07
subject "Additional documentation"
```

Layout used by this skill:

```text
Neo6502_nonelib/
  none.lib        runtime library (crt0.o, console, file I/O, cc65 none objects)
  crt0.o crt0.s
  get_morpheus_vers.o get_morpheus_vers.s
  open/read/write/close/lseek .o/.s
Neo6502_libs/
  api.lib         the ten api* helpers
  api/            helper sources
Neo6502inc/
  neo6502.h       groups 1,2,3,4,8 and misc constants
  neo6502apilib.h api.lib prototypes
  neo6502.asm.inc assembly constants
HelloNeo6502-CC65/
  neo6502.cfg     linker config (STARTADDRESS $0800, RAM $0800-$F5FF, stack $0400)
  hello.c ...
Test-CC65-IO/     file/console I/O reference program
```

### Firmware

```text
https://github.com/paulscottrobson/neo6502-firmware
commit a0bc7c959244145f87283a7665767d4d215406a9
date   2026-12-03
```

Relevant files read for this skill:

| Area | Path |
|------|------|
| Group 1 system | `core/firmware/common/config/system/group1_system.inc` |
| Group 2 console | `core/firmware/common/config/display/group2_console.inc` |
| Group 3 file I/O | `core/firmware/common/config/system/group3_fileio.inc` |
| Group 4 maths | `core/firmware/common/config/mathematics/group4_*.inc` |
| Group 5 graphics | `core/firmware/common/config/display/group5_graphics.inc` |
| Group 6 sprites | `core/firmware/common/config/display/group6_sprites.inc` |
| Group 7 controller | `core/firmware/common/config/miscellany/group7_controller.inc` |
| Group 8 sound | `core/firmware/common/config/miscellany/group8_sound.inc` |
| Group 11 mouse | `core/firmware/common/config/miscellany/group11_mouse.inc` |
| Group 12 blitter | `core/firmware/common/config/system/group12_blitter.inc` |
| Graphics implementation | `core/firmware/common/sources/interface/gfxcommands.cpp` |
| Console implementation | `core/firmware/common/sources/interface/console.cpp` |
| Sprite implementation | `core/firmware/common/sources/interface/sprites.cpp` |
| Display/palette | `core/firmware/common/sources/interface/graphics.cpp`, `include/interface/palette.h` |
| Blitter implementation | `core/firmware/common/sources/interface/blitter.cpp` |
| File loading into graphics memory | `core/firmware/common/sources/interface/fileinterface.cpp` |
| API listing generator | `core/firmware/common/config/**` (`DOCUMENTATION` blocks) |

`api-listing.md` is generated into `bin/` by the firmware build; it is not
checked in. Read the `.inc` dispatchers directly when the listing is missing or
stale.

### Toolchain

```text
cc65 V2.19 - Git 0264732
built in WSL; cl65/cc65/ca65/ld65 on PATH for the verified build
```

The Windows machine used here did not have a native `cl65.exe`; `build.ps1`
delegated to WSL. The starter's `build.ps1` uses a native `cl65.exe` if one is on
`PATH`.

### Emulator and packaging

```text
Windows emulator: T:\bobwi\Projects\neo6502\neo.exe
exec.zip:         T:\bobwi\Projects\neo6502\exec.zip
Linux/WSL emulator: /home/bob/Documents/neo6502/neo (present, X11 script untested)
```

`exec.zip` is a Python zipapp that reads a raw binary and emits the `.neo`
container. The starter packages with load `$0800`, exec `$0800`.

## Verified evidence

### Compiled and run (Windows emulator)

The starter (`templates/starter/`) was built with the pinned runtime and run in
the Windows emulator. Observed:

- Console output: `Neo6502 C starter`, `cc65 + none.lib + api.lib`.
- Firmware API version `1.0.0` (group 1 function 11).
- Console size `53x30` (group 2 function 9, width then height).
- Controller read `$00` with nothing pressed (group 7 function 1).
- Graphics defaults, colour, filled rectangle, line, and pixel-positioned text
  visible on the graphics layer.
- `neoKeyStatus`/key wait path, then return to NeoBASIC: the post-key screenshot
  decoded `Welcome to NeoBasic`.

The Windows smoke check (`scripts/neo_c_smoke.ps1`) was run end-to-end with
`-Expect 'Neo6502 C starter','Firmware API: 1.0.0','Console: 53x30'` and
`-Key space`. It captured before/after screenshots and decoded the console.

### Wrapper verification harness (missile_command project, c-port branch)

A dedicated harness (`c/wraptest.c` in the `neo_missle_cmd` repository) exercised
every wrapper this project's C port depends on, asserted through the scripted
smoke check with keyboard and mouse injection. Verified at runtime:

- graphics bank load: group 3 function 2 with destination `$FFFF`, `DERROR 0`,
  raw `graphics.gfx` (no NEO header) into the 32 KB graphics object memory.
- graphics function 7 draw (`image $80` = 16x16 sprite 0) plus read-pixel
  readback matching the bank's nibble data exactly (colours 7 and 1).
- sprites: set/position round trip (centre 160,120), collision (5 px apart,
  radius 6 → 1), hide → collision 0.
- mouse: present, state, move (injected `WM_MOUSEMOVE` produced changing
  firmware coordinates), button press via injected click.
- key status: injected left-arrow key held state (HID `0x50`).
- blitter: simple copy round trip CPU → `$90` → CPU with busy polls, and a
  complex 4x8 descriptor copy with stride; both `DERROR 0`, data verified.
- stdio: `fopen`/`fprintf`/`fgets`/`fclose`/`remove` round trip on the emulator
  storage directory.
- Two fixes came out of this harness, both in the test tooling, not the
  wrappers: the graphics-bank header fields are `[1]`=tiles, `[2]`=16x16
  sprites, `[3]`=32x32 sprites (see `references/graphics.md`), and Windows
  arrow keys need the extended-key bit on `WM_KEYDOWN`.

### Compiled but not runtime-tested

These wrappers exist in `neo6502_api.c` and compile, but have **not** been
exercised at runtime here:

- palette get/set/reset
- pixel write (read was verified; write was not)
- ellipse drawing
- sprite reset (set/hide/position/collision were verified)
- mouse move and show/hide (state and present were verified)
- sound: reset all, play preset, queue, channel reset, status
  (queue-count reads verified; fn 7 and presets >= 0x14 verified
  *non-functional* on the tested emulator build - see pitfalls)
- blit image (function 4; simple and complex copies were verified)
- graphics function 37 frame count
- controller count and per-index read (functions 2 and 3)

The system timer (group 1 function 1) was verified later by the missile
command port's Phase 2 profile run: 89 timer-paced frames between boots
proved `neoGetTimer32` advances correctly.

Do not treat "compiles" as "verified". See `references/testing.md` for how to
test each one.

### Documentation claims corrected against firmware source

| Claim in API listing/header | Firmware behaviour | Reference |
|-----------------------------|--------------------|-----------|
| Console size is height,width | `CONGetScreenSizeChars` writes width,height | `references/api.md` |
| Graphics text uses character cells | `GFXScaledText` uses pixel coordinates, 6 px advance | `references/graphics.md` |
| Sprite 32x32 is flags bit 0 | `SPRUpdate` uses `image & 0x40`; flags ignored for size | `references/graphics.md` |
| `PAPER_BLACK_TRANSP` is transparent | Masked to 0 (black); console always writes paper pixels | `references/runtime.md` |
| Random integer uses P0/P1 | Group 4 is register-based; uses Register 1 | `references/api.md` |
| `neoCls()` clears only console | Also clears graphics, resets defaults, homes cursor | `references/runtime.md` |
| `api.lib` has graphics helpers | It has only ten system/console helpers | `references/api.md` |
| `API_FN_SYSTEM RESET` | Malformed macro in `neo6502.h` | `references/pitfalls.md` |

## What was not verified

- The Linux/X11 smoke script (`scripts/neo_c_smoke.sh`) has not been run here.
  It is marked UNVERIFIED in the script and in `references/testing.md`.
- The Windows `PrintWindow` capture depends on the SDL window being visible and
  not minimised. A headless session will fail to find or capture the window.
- The decoder's palette and geometry defaults fit the local emulator at scale 3.
  Other builds may differ.
- Firmware behaviour can change after the pinned commit. If you update the
  runtime or emulator, re-check the entries above against the new firmware.

## Updating

```sh
.opencode/skills/neo6502-c-programming/scripts/setup-upstream.sh
```

or on Windows:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .opencode\skills\neo6502-c-programming\scripts\setup-upstream.ps1
```

The scripts clone `PeteGollan/Neo6502-programs` or run `git pull --ff-only`, then
check for `none.lib`, `api.lib`, `Neo6502inc`, and `HelloNeo6502-CC65`. If the
upstream layout changes, update this file and `references/toolchain.md`.

To inspect the firmware yourself:

```sh
git clone --depth 1 https://github.com/paulscottrobson/neo6502-firmware.git
```

Read `core/firmware/common/config/**` for parameter layouts and
`core/firmware/common/sources/interface/**` for behaviour. Do not add the clone to
a C include path.

## Licence and attribution

- `PeteGollan/Neo6502-programs` is the runtime/build base; keep its licence and
  attribution with any copied files.
- `paulscottrobson/neo6502-firmware` is the firmware specification; this skill
  quotes behaviour, not code, from it.
- The NeoBasic skill's console decoder and font table are reused by the C smoke
  scripts; see `.opencode/skills/neobasic-programming/`.
