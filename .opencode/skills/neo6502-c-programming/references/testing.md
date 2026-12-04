# Building and runtime verification

A clean compile is necessary but not sufficient. This skill distinguishes three
levels of evidence:

| Level | Evidence | What you may claim |
|-------|----------|--------------------|
| Compiled | `cl65` exit 0, `.neo` produced | The code compiles and links |
| Started | Emulator window appears, program does not crash | The entry point and startup run |
| Asserted | Scripted screenshot decode matches expected text, or a checked hardware read-back | The specific behaviour was observed |

The starter reached level 3 for console/system/graphics basics on Windows.
Several other wrappers are only level 1. Do not upgrade those claims without a
run.

## 1. Compile and package

Linux/WSL:

```sh
cd .opencode/skills/neo6502-c-programming/templates/starter
NEO_C_ROOT=/path/to/Neo6502-programs ./build.sh
```

Windows:

```powershell
cd .opencode\skills\neo6502-c-programming\templates\starter
$env:NEO_C_ROOT = 'C:\src\Neo6502-programs'
.\build.ps1
```

Success conditions:

- Exit code 0, no compiler or linker errors.
- `main.nee` and `main.neo` exist and are newer than the sources.
- `main.map` shows `STARTUP` at `$0800` and a `__STACKSIZE__` of `$0400`.
- The `.neo` header records load `$0800`, exec `$0800`.

Quick map check:

```sh
grep -E 'STARTUP|__STACKSIZE__|CODE|RODATA|DATA|BSS' main.map | head -n 20
```

Check the `.neo` header (first 32 bytes; the exact layout is documented by
`exec.zip` output):

```powershell
Format-Hex -Path main.neo -Count 32
```

## 2. Run manually

```sh
neo main.neo
```

Use the packaged `.neo`, not the raw `.nee`, and do not add `@800 cold`. A window
should appear with the program output. If it does not:

1. Confirm `main.neo` is newer than `main.c`.
2. Confirm the `.neo` header addresses.
3. Run the raw binary only for debugging (`neo main.nee@800 run@800`) and expect
   no automatic return-to-BASIC.
4. Check the emulator log or console for loader errors.

## 3. Scripted Windows check (verified)

`scripts/neo_c_smoke.ps1` starts the emulator, waits for its window, captures
the client area with `PrintWindow`, decodes the 53x30 console grid with the
NeoBasic skill's pixel decoder, asserts expected strings, and can inject keys
afterwards.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -Command "& '.opencode\skills\neo6502-c-programming\scripts\neo_c_smoke.ps1' '.opencode\skills\neo6502-c-programming\templates\starter\main.neo' -Expect 'Neo6502 C starter','Firmware API: 1.0.0','Console: 53x30'"
```

With `powershell -File script.ps1`, a comma-separated `-Expect` list is passed as
one string. Use `-Command` as above, or put the invocation inside a `.ps1`
wrapper such as `templates/starter/smoke-test.ps1`.

Options:

| Option | Purpose |
|--------|---------|
| `-Expect 'a','b'` | Strings that must appear in the decoded console. |
| `-Key space` | Inject a key after the first capture (repeatable). Arrows and navigation keys are sent with the Windows extended-key bit so SDL sees them. |
| `-KeyHold 'right,1.2'` | Hold a key for N seconds (repeatable) so `neoKeyStatus` polling sees held state. Pass each `'name,seconds'` as its own quoted element; a bare comma list is split into separate parameters. |
| `-Keys` | Launch the emulator with the `keys` loader argument. Without it a bare ESC exits the emulator; with it ESC reaches the program (Ctrl+ESC exits). Required for any run that injects ESC. |
| `-MouseMove '480,360'` | Post `WM_MOUSEMOVE` at client coordinates (repeatable); the emulator scales these to firmware mouse coords. |
| `-MouseClick` | Left-button press/release at the last moved position. |
| `-PostKey space` | Keys pressed after the mouse steps. Injection order is `-Key` → `-MouseMove` → `-MouseClick` → `-PostKey`; interleave by running the script more than once. |
| `-ExtraArgs 'exec','keys'` | Extra emulator loader arguments appended after the program token (e.g. run a BASIC source: `-Program 'game.bas@page' -ExtraArgs 'exec','keys'`). |
| `-Fg '255,241,232'` | Expected console foreground. The default `204,204,204` matches the starter's ink; programs using `ink 7` (white) need this override. |
| `-Storage DIR` | Pass `path:DIR` to the emulator. |
| `-Emulator PATH` | Override the emulator; otherwise `NEO_SMOKE_EMULATOR` or known paths. |
| `-WorkDir DIR` | Screenshot/log output directory (default `%TEMP%\neo-c-smoke`). |
| `-Fg`, `-Bg` | Expected console RGB, default `204,204,204` / `0,0,68`. |
| `-X0 -Y0 -Cw -Ch` | Console geometry, default `27 60 18 24` at scale 3. |

The starter also ships `templates/starter/smoke-test.ps1`, which invokes the
script with the expected text:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File `
  .opencode\skills\neo6502-c-programming\templates\starter\smoke-test.ps1
```

**Verified result:** the starter's console text decoded correctly, `-Key space`
returned the program to NeoBASIC, and the post-key screenshot decoded
`Welcome to NeoBasic`.

### Why the defaults are what they are

- The Windows emulator at `scale=3` produces a 1008x840 window.
- The console origin is `x0=27`, `y0=60`; each cell is `18x24`.
- The starter's observed console is light grey `204,204,204` on dark blue
  `0,0,68`.
- Other emulator builds use different palettes (the NeoBasic skill observed
  green on black under WSL). Override `-Fg`/`-Bg` if the decoded text is empty
  or inverted.

The decoder compares glyph pixels against the firmware 5x7 font. Known
limitation: `g` and `q` share a cell except for a row the decoder ignores, so
`guit` may mean `quit`. It decodes text only; sprites and palette effects are
not asserted.

## 4. Scripted Linux/X11 check (unverified)

`scripts/neo_c_smoke.sh` is the direct counterpart, using `xdotool` to find and
activate the window and ImageMagick `import` to capture it:

```sh
.opencode/skills/neo6502-c-programming/scripts/neo_c_smoke.sh \
  main.neo \
  --expect "Neo6502 C starter" \
  --key space \
  --workdir /tmp/opencode/neo-c-smoke
```

Requirements: Linux/WSL with X11, `xdotool`, `import`, Python 3 with Pillow.
**This script has not been run end-to-end here.** The Windows script was
verified instead. If you run it, record the result and update this section.

## 5. Testing hardware state, not just text

Console text is the easiest output to assert, but games draw pixels and move
sprites. For those:

- Capture the screenshot and keep it for comparison.
- Read back state through the program itself: print `neoReadPixel(x,y)`,
  `neoSpritePos()`, controller bits, or a checksum to the console, then assert
  that text with the smoke script. This converts a visual claim into a decoded
  console claim.
- For palette checks, `neoGetPalette()` and print the RGB values.
- For blitter checks, copy a known buffer to graphics memory, wait for busy to
  clear, then read pixels back and print them.
- For file I/O, write a file, close it, reopen it, read it, and print a checksum.
  Confirm the file appears in the emulator storage directory.

Example pattern:

```c
neoWritePixel(10, 10, 42);
printf("pixel=%u\n", (unsigned)neoReadPixel(10, 10));
```

If the printed value is not 42, the wrapper or the coordinate is wrong; do not
move on to sprites.

## 6. Input injection

The emulator reads SDL keyboard events, not stdin. Never pipe a program's input
to the emulator process.

- Windows: `-Key space`, `-Key return`, `-Key escape`, `-Key left`, or a virtual
  key number. The script posts `WM_KEYDOWN`/`WM_KEYUP` to the window.
- Linux/X11: `--key space` uses `xdotool key`.
- `neoReadChar()`/`getchar()` see queued ASCII. `neoKeyStatus()` sees physical
  HID usage codes, which are different numbers from SDL/virtual-key codes.

To test held-key movement, inject key-down, capture, then key-up. The Windows
script's `-Key` sends a quick press/release; for held-state tests add a custom
step or use debug prints.

## 7. Common failure signatures

| Symptom | Likely cause |
|---------|--------------|
| No window | emulator path wrong, or program packaged badly |
| Window appears then closes | startup crash; check the map and stack, and whether an API call hangs |
| Text decodes as garbage | wrong fg/bg, scale, or geometry; capture and inspect the PNG |
| Empty decoded text | program wrote to graphics, not console, or the palette override is missing |
| Program hangs on first API call | called before firmware ready or wrote the wrong group |
| Returns to a black screen | `main` returned but the program left the console/graphics in a bad state |
| No `main.neo` | packaging step skipped or `exec.zip` path wrong |
| Emulator loads header bytes as code | used `main.neo@800 cold` |

## 8. Regression testing a port

When porting `missile_command.bsc` or changing wrappers:

1. Keep the BASIC build working.
2. Build the C version to a separate file (`mc.neo`).
3. Run both with the same scripted input and compare decoded console text where
   possible.
4. For graphics, capture before/after screenshots and compare dimensions,
   palette, and key regions. A pixel-diff is stronger than a glance.
5. Record which behaviours were asserted and which were only observed.

## 9. Reporting

State exactly:

- The build command and its exit status.
- The run command and how long the program was observed.
- Which expected strings were asserted, and the output directory.
- Which wrappers or visuals were **not** tested.
- Any emulator-specific override (scale, palette, geometry, storage path).

Do not write "works" for an unverified wrapper. "Compiles; sprite path
unverified" is the honest and useful statement.
