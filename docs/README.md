# Missile Command — C port (cc65)

The game itself: a Neo6502 Missile Command written in C, built with
[cc65](https://cc65.github.io/) and PeteGollan's `Neo6502-programs`
runtime. **This C build is the project's source of truth.** It began as a
port of the project's NeoBasic game and carries the Atari-arcade touches
listed under [Differences](#differences-from-the-neobasic-version).

The NeoBasic original (`missile_command.bsc`) was retired when the port
completed and is recoverable from git history (present through commit
`be5ca2f`). The port record in
[`../port-to-c-plan.md`](../port-to-c-plan.md) documents every phase,
every measurement, and every deliberate deviation — including the parts
that now follow the original *arcade* ROM rather than the BASIC game.

## Status

- Phases 0–11 are complete and verified: wrapper/runtime checks, static scene,
  input, ABMs, explosions, enemies, deferred repaints, scenery blitter cache,
  game flow/high score, frame measurement, sound, and the jet/saucer/smart-bomb
  enhancements.
- Full-kernel parity harnesses (`abmtest`, `exptest`, `enetest`) match the
  NeoBasic oracle programs with zero differences for kinds 0/1 enemies, ABMs,
  and explosions.
- Measured frame cost: **9.79 cs per full update + draw cycle** at the
  maintained 8 enemy / 8 ABM / 5 explosion load (100 Hz firmware timer). The
  NeoBasic build was 16.35 cs for half a sweep (~33 cs full), so the C build is
  roughly 3.3× faster per full sweep.
- Everything below has been run in the Windows emulator. It has **not** been
  tested on physical Neo6502 hardware.

## Requirements

| Component | Purpose | Notes |
|-----------|---------|-------|
| cc65 / `cl65` | 65C02 compiler and linker | `build.sh` uses `$CL65`, `cl65` on `PATH`, `/tmp/neocskill/cc65/bin/cl65`, or `~/cc65/bin/cl65`. |
| PeteGollan `Neo6502-programs` | `crt0.o`, `none.lib`, `api.lib`, headers | Vendored at `.opencode/skills/neo6502-c-programming/vendor/Neo6502-programs`; fetch it with the setup script below. |
| Python 3 + `exec.zip` | Package `mc.nee` into `mc.neo` | Auto-found in `../neo6502/exec.zip` or `~/Documents/neo6502/exec.zip`; override with `NEO_EXECZIP`. |
| `neo` emulator | Run the packaged program | The Neo6502 emulator (`neo.exe` on Windows), **not** the unrelated `neo-cli` package. Either on `PATH` or invoked by full path. |
| `storage/graphics.gfx` | Sprite bank (crosshair, flyers, smart heads) | Present in the repository; must be the current 17-sprite bank. |

Fetch the cc65 runtime once:

```sh
# Linux / WSL, from the project root
.opencode/skills/neo6502-c-programming/scripts/setup-upstream.sh
```

```powershell
# Windows, from the project root
powershell -NoProfile -ExecutionPolicy Bypass -File `
  .opencode\skills\neo6502-c-programming\scripts\setup-upstream.ps1
```

The skill's toolchain reference explains installing cc65 itself:
`.opencode/skills/neo6502-c-programming/references/toolchain.md`.

## Build

From the project root (the build scripts, the neo6502.cfg linker
config, and the packaged mc.neo all live there):

```sh
./build.sh              # Linux or WSL
./build.sh --no-package # link only; produce mc.nee without packaging
```

```powershell
.\build.ps1             # Windows; uses native cl65, else delegates to WSL
.\build.ps1 -NoPackage  # link only
```

The build links these sources with
`--static-locals -t none -C neo6502.cfg -O --cpu 65c02`:

```text
src/main.c src/game.c src/entities.c src/collide.c src/input.c
src/render.c src/scenery.c src/ui.c src/sounds.c src/neo6502_api.c
```

Add `--dist` (`-Dist` on Windows) to also assemble a distribution into
`dist/`: the `msl-cmd/` subfolder receives the packaged `mc.neo`, the
sprite bank `graphics.gfx`, and a README.txt (the game loads the bank
from the emulator storage root, so the unzipped folder can serve as the
storage path: `neo path:dist/msl-cmd dist/msl-cmd/mc.neo`).  The folder
is zipped to `dist/msl-cmd.zip`.  `--dist` requires packaging (it
cannot be combined with `--no-package`).  This is the publish step, not
part of a normal build: `dist/` is committed, so rebuild it (and commit
the refreshed folder and zip) only when publishing a release.

The dist keeps the bank in the `msl-cmd/` subfolder so it cannot
collide with another game's graphics.gfx on a shared drive.  The game
supports both layouts: at boot a storage probe chdirs into
`msl-cmd/` when the storage root has no graphics.gfx but the subfolder
does (the firmware supports chdir), so the bank, `HIGS` and
`BLIT.ENABLE` all resolve inside the subfolder - verified in the
emulator (both layouts) and reported working on real hardware from the
subdirectory (`tests/storprobe.c` pins the steps).

and produces:

- `mc.nee` — linked binary at `$0800`
- `mc.neo` — `exec.zip` container with load/exec headers (the runnable file)
- `mc.map` — linker map (useful for RAM/stack questions)

Packaging can be done manually if `exec.zip` is not where the scripts expect:

```sh
python3 /path/to/exec.zip mc.nee@800 run@800 -omc.neo
```

Useful environment variables:

| Variable | Effect |
|----------|--------|
| `NEO_C_ROOT` | Path to the `Neo6502-programs` checkout. |
| `NEO_EXECZIP` | Path to `exec.zip`. |
| `CL65` | Path to `cl65`. |
| `MC_EXTRA_FLAGS` | Extra compiler flags, e.g. `-DMC_PROFILE` or `-DMC_DEBUG`. |

`MC_DEBUG` prints scene pixel probes for scripted checks. `MC_PROFILE` records
frame/pass timings in `storage/PROFILE.DAT`. Both are compile-time options;
the shipped build defines neither.

Generated `.nee`, `.neo`, `.map`, `.o`, and `.s` files are build artefacts and
are ignored by git. Do not edit them by hand.

## Run

`neo` below means the **Neo6502 emulator** (`neo.exe` on Windows), not the
unrelated `neo-cli` package. On this machine the emulator is at
`T:\bobwi\Projects\neo6502\neo.exe` and is not on `PATH`, so invoke it by full
path.

Run from the **project root** so the emulator's storage maps to the repository
`storage/` directory. In PowerShell:

```powershell
& 'T:\bobwi\Projects\neo6502\neo.exe' 'mc.neo' 'keys'
```

If the emulator directory is on `PATH`, the shorter form works:

```sh
neo mc.neo keys
```

The packaged `mc.neo` sits in the project root next to the build scripts.

`keys` is an emulator loader argument that lets the program receive `ESC`
(without it, a bare `ESC` closes the emulator; `Ctrl+ESC` still does).
The VS Code task **C: run emulator** uses the same full-path command.

To make `neo` available in new terminals, add the emulator directory to your
user `PATH` once:

```powershell
$emulator = 'T:\bobwi\Projects\neo6502'
$userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
[Environment]::SetEnvironmentVariable(
    'Path', "$userPath;$emulator", 'User')
```

Close and reopen the terminal, then `neo mc.neo keys` works from the project
root.

If the emulator cannot see the repository storage, pass it:

```sh
neo path:storage mc.neo keys
```

The game loads `graphics.gfx` from the emulator storage root. The current
`storage/graphics.gfx` contains 17 sprites and is required for the flyers and
smart-missile heads. The high score is read from and written to `HIGS` in the
same storage directory (plain text, compatible with the NeoBasic build).
`BLIT.ENABLE` in storage keeps the cached-scenery fast path enabled.

You can also use the VS Code task **C: run emulator** (`.vscode/tasks.json`).

## Controls

| Input | Action |
|-------|--------|
| Arrow keys or mouse | Move the aiming crosshair. |
| `Z` or left mouse button | Launch an ABM at the crosshair. |
| `Z` or left mouse button on title | Start the game. |
| `Y` on game over | Replay a fresh game. |
| `N` or `ESC` on game over | Quit to NeoBASIC. |
| `ESC` | Quit the game and return to NeoBASIC. |

On the game-over screen fire and mouse clicks are deliberately ignored, so a
stray click cannot restart the game.

## Gameplay

The rules, carried over from the BASIC build (and, where later changed, from
the arcade ROM):

- Six cities flank one central ABM base. Up to 10 ABMs are loaded at once, with
  30 per wave.
- At most 8 ABMs are in flight at once — the arcade's own slot count
  (`LaunchAbm` scans 8 in the rev 3 ROM). On top of that, the arcade's fire
  budget applies: a press is refused when in-flight + exploding ABMs reach 16,
  or when total active ordnance (both sides plus explosions, flyers included)
  reaches 20. A refused press plays the `tweet tweet` chirp, exactly like the
  arcade's can't-fire sound.
- Incoming missiles spread across the *untargeted alive cities* (arcade
  `SetIcbmTarget`), and the launcher is only attacked once no untargeted city
  remains — or once a wave has destroyed/targeted 3 cities (the arcade's
  per-wave cap; from that point the rest of the wave aims at the launcher).
  A destroyed city is never targeted again just because a roll hit it.
- ABMs fly at the arcade's middle-launcher rate — 7 path-units per frame
  (`UpdateAbms` $53dd) scaled to our playfield ≈ 445 px/s (17.8 px per
  4 cs tick). Incoming missile speeds come from the arcade's per-wave
  table (`icbm_spd` $60a3/$60b2): 1 px every delay+1 frames at 60 Hz,
  scaled ×1.06 so the 212 px fall takes the same time as the arcade's
  200 px fall — wave 1 ≈ 19 s to cross, wave 15 ≈ 3.3 s.
- The arcade's full-speed rule applies: once you have no unfired ABMs,
  no ABMs in flight and no explosions, the movement delay zeroes and
  everything moves at 1 px per frame until the wave ends (arcade
  `CheckWaveDone` $5a1e).
- ABMs pass through incoming missiles and explode at the position targeted
  when fired; the explosions destroy nearby enemies. Blasts are the arcade's
  octagonal rings: 28 radius steps (0→13→0 native, playfield-scaled to 16),
  one step every ~5 frames (4 blasts update per frame in a round-robin
  over all 20 slots; the port's rolling cursor never skips a slot even
  when the update pass hits its deadline), so a blast lives ~2.33 s and kills inside its current radius band.
  One deliberate deviation: the arcade only collision-tests the set of 4
  blasts updated each frame (its own documented "missiles can sneak
  through" quirk, harmless at its 1 px/frame missile speed); the port tests
  every alive blast every frame, because our faster missiles would tunnel
  through the band between 5-frame checks.
- Ballistic missiles score 25; smart bombs score 125. Unused ABMs
  score 5 and surviving cities score 100 at wave end, all multiplied by the
  wave multiplier.
- A spare city is earned every 10,000 points. Destroyed cities stay dead
  for the rest of the wave (arcade `$55d6`); spares deploy between waves,
  filling randomly chosen destroyed slots (arcade `$5df4`, "BONUS CITY").
  The game ends only at wave end when no cities and no spares remain
  (arcade `$5d1b`) - every city can be destroyed and the wave still plays
  out, missiles falling through to the launcher. The `.bsc` replaced
  destroyed cities instantly mid-wave and ended the game on the last
  city - removed.
- From wave 2, one ballistic missile per wave can split into three additional
  missiles at a random point (reusing the proven `Split.Enemy` path).
- Smart bombs arrive from wave 7 and dodge explosions using the arcade
  algorithm (see differences). The `.bsc`-era blue-trail "cruise" missile
  (kind 1) was removed for arcade parity: the arcade ROM has one incoming
  trail colour (DrawMslTrail `$66f7`, slots 8-15 = ICBMs and bombs) and
  draws bombs as a trail-less sprite marker.
- High score lives in `storage/HIGS`.

Two faithful quirks are intentionally preserved: the first wave clears as
`WAVE 0 CLEARED`, and the title screen says `ATARI 2600`.

When the last city falls, the game-over screen asks
`PLAY AGAIN (Y/N)?`. `Y` starts a fresh game; `N` (or `ESC`) returns to
NeoBASIC. Fire and mouse clicks are ignored there, so a stray click
cannot restart the game by accident. The high score is saved before
the screen is shown.

## Differences from the NeoBasic version

### Performance and internals

- The C port uses the NeoBasic build's accepted optimisations as its **default
  path**: launch-time fixed-point ABM paths, explosion-centric collision,
  deferred dynamic redraw, the 8-ABM overload guard, oldest-slot explosion
  reuse, and pixelated explosions.
- The BASIC `enemy.zone` / `zone.item` X-buckets are **not ported**. They were
  a BASIC CPU optimisation; C scans the eight enemy slots linearly, which is
  behaviourally identical and nearly free. Zones can be added back if the frame
  budget ever needs it.
- All state is file-scope static (no heap and no large stack arrays), matching
  the 1 KB stack and the `--static-locals` build. The code has no recursion and
  is not reentrant.

### Limits, verified against the arcade (rev 3 ROM)

Checked against the disassembly at
[6502disassembly.com/va-missile-command](https://6502disassembly.com/va-missile-command/MissileCommand.html):

- **8 in-flight ABM slots** — arcade `LaunchAbm` scans 8; the NeoBasic
  build's 8 slots match the arcade, not just the frame budget.
- **8 enemy slots, shared** — the arcade walks 8 ICBM/smart-bomb slots
  ("up to 8 bombs/ICBMs"); the port's kinds share 8 slots the same way.
- **20 explosion slots** — the arcade wraps `next_expl_slot` at 19; the
  NeoBasic build used 10 (a BASIC CPU compromise). The C port carries
  the arcade's 20, with the same oldest-slot reuse policy.
- **Arcade fire budget** — a press is refused when in-flight + exploding
  ABMs reach 16, or when total active ordnance (both sides, explosions,
  flyers) reaches 20; the NeoBasic build only had the coarser
  `abm.active >= 8` opt-in guard, which the port keeps alongside the
  arcade budgets. Refused presses play the `tweet tweet` chirp (the
  arcade's can't-fire SFX preset is rejected by this firmware).
- Partially ported: the arcade's "nothing to shoot at" rule.  The refuse
  half is carried by the no-enemy guard, extended with the flyers: with
  no missiles but the jet or saucer up, firing is allowed (the arcade
  lets you shoot them down); with a truly empty sky the press is
  refused.  Only the crosshair HIDING remains unported.

### Sound (new)

The NeoBasic game is silent. The C build has a four-channel Atari-style sound
layer (`sounds.c`):

- enemy-fall siren on channel 0 (a queued falling tone that repeats through the
  engine's 100–1200 Hz window),
- rising ABM launch on channel 1,
- a `tweet tweet` double chirp on channel 1 when a fire press cannot launch —
  all 8 ABMs are in flight, the base is out of ammo, or the arcade fire budget
  (16 ABM-related / 20 total ordnance) is exhausted,
- alternating detonation rumbles on channels 2/3, so overlapping explosions do
  not cut each other off,
- impact hits, plus short wave-start and game-over jingles.

The tested emulator build silently ignores sound function 7 and SFX presets
`>= 0x14`; the shipped code avoids both and uses the engine tones plus
`EXPL_LONG` (`0x13`). Sound behaviour may differ on other firmware builds.

### Jet and flying saucer (new)

From wave 2, each wave can send a **jet** (50% chance) and a **flying saucer**
(25%) across the sky. Both spawn after a random delay, at a random altitude,
in a random direction. If not shot down before their random drop point, they
release one kind-0 MIRV at that point — a normal ballistic, so the
once-per-wave midair split check applies to it too.

- Flyers move 1.5 px per update cycle (25% slower than the first 2 px pass),
  with an 8.8 remainder. Pacing is cosmetic and tied to frame rate, so flyers
  slow down under heavy load.
- A flyer kill scores 100 × wave multiplier, chains an explosion, and can award
  a bonus city.
- A flyer blocks the wave end while it is alive **or still scheduled**, and a
  dropped MIRV must resolve (including its splits) before the wave can end, so
  a wave never finishes under an active flyer.
- Flyers are not wave obligations themselves; they are optional events.

### Smart missiles (behaviour change)

The `.bsc` smart-bomb dodge reverses `vx` on every danger tick. The C port
replaces it with the **original arcade algorithm**, ported from the rev 3
disassembly at
[6502disassembly.com/va-missile-command](https://6502disassembly.com/va-missile-command/MissileCommand.html)
(`$630d–$64cf`):

- movement is quantized to 16 directions in exact 8.8 cos/sin 22.5° steps;
- proximity is tested on the arcade's eight-point diamond, geometrically
  against the explosion slots (the arcade peeks framebuffer pixels; its false
  positives on missile heads and the ABM target `X` are not ported);
- the desired direction uses the arcade's slope bands and sign quadrants; the
  evade probes ±9 angles with the quadrant masks, falls back to ±4 in 8-dir
  space, then goes direct;
- below wave 9 smart bombs never dodge upward (arcade `$6327`);
- within 8 px of the screen sides, 25 px of the top, or 45 px of the ground
  they fly direct;
- the evade step replaces velocity movement for one update batch and re-aims
  next batch, so bombs return to their direct path instead of permanently
  reversing.

Smart missiles are drawn as the arcade's magenta downward half-diamond
**sprite** with **no trail line**. The `.bsc` optimisation drew a plain line.
The old `.bsc` kind-2 trajectories in `eneref.bsc` are therefore superseded;
its kind-0 sections remain valid parity references (the kind-1 "cruise"
type was removed - see the game-rules notes above).

### Explosions (behaviour change)

The arcade draws each blast as a filled octagon built from one-pixel ring
outlines that expand to radius 13 native px and collapse, walking its
28-entry radius table one step per explosion update (4 blasts update per
frame in a round-robin over all 20 slots - the port uses a rolling
cursor, so the per-pass deadline can slow the rotation but never skip a
slot; one step every ~5 frames → a blast lasts
~2.33 s). Rings paint while expanding and erase while shrinking; the
collision band is the current radius (the port keeps a small margin:
hit = r+5). The .bsc drew solid pink boxes growing to 56 px and expiring
after 36 updates — superseded. Collisions still test centre distances
against the band (tested every frame for every alive blast — see the
Phase 24 tunneling fix), so kills and the smart-bomb evade behave as
before, at the arcade's size. Rendering cost note: the port reproduces
the arcade's ring union with ~11 grouped solid rects per update
(render_blast_fill) rather than per-pixel ring draws — the per-pixel
version measured 57.68 cs/cycle at the maintained load (the ROM writes
pixels into its framebuffer directly; the Neo6502 costs an API
transaction per draw). The arcade palette-cycles the blast colour each
frame; the port uses the static blast ink (documented deviation). (The arcade palette-cycles the blast colour each
frame; the port uses the static blast ink.)

### Game-over replay (new)

The `.bsc` ended the program after `Show.Game.Over`. The C build loops: the
game-over screen asks `PLAY AGAIN (Y/N)?` and reads the answer from the
keyboard — `Y` replays a fresh game, `N` (or `ESC`) quits to NeoBASIC.
Fire and mouse clicks are **ignored** on that screen: a click at the end
of a game restarted too easily. `main.c` wraps the game session in a
replay loop; `ui_show_game_over` returns which answer was given.

### Speed system (ported from the arcade ROM)

- **Incoming missiles/bombs** move 1 px every delay+1 frames at 60 Hz,
  with the per-wave delay from the arcade's `icbm_spd` tables ($60a3/$60b2,
  wave capped 15). Scaled ×1.06 to our fall distance (212 px vs ~200), the
  fall *times* match the arcade exactly: wave 1 ≈ 19 s, wave 5 ≈ 5 s,
  wave 15 ≈ 3.3 s. The .bsc's `(90+12w)*64/25` formula (2× the arcade at
  wave 1, flattening to 80 px/s) is superseded.
- **The full-speed rule** (arcade `CheckWaveDone` $5a1e–$5a38): once the
  player has no unfired ABMs, no ABMs in flight and no explosions, the
  delay zeroes and everything moves at 1 px per frame until the wave
  ends — the arcade's hurry-up once your ammo is spent.
- **ABMs** use the arcade's middle-launcher rate (7 path-units per frame,
  `UpdateAbms` $53dd; outer launchers move 3) scaled like the falls:
  ≈ 445 px/s. Our single central base maps to the arcade's middle
  battery; if you prefer the outer-launcher pace it is one constant
  (`ABM_VSCALE` 1957).
- **Smart-bomb dodges** move at the bomb's own speed (the arcade's evade
  move is 1 px per gated move — the same rate as normal motion), so the
  evade step scales with the wave speed.
- Not ported: the arcade's spawn *pacing* (altitude-gated launch batches,
  `LaunchIcbms` $5678) — the port keeps the .bsc's timer-based spawn
  pacing. With the slower arcade falls, early waves now have more
  simultaneous missiles in the air.

### High score

The C loader uses `atol` (32-bit). cc65's `atoi` is only 16-bit, so a real
`38450` save previously wrapped to `-27086`. The file format is unchanged and
still shared with the NeoBasic build.

### Not ported

BASIC-only infrastructure is intentionally absent:

- the benchmark harness and `PROFILE.*.DAT` writers (the C build uses the
  compile-time `MC_PROFILE` option instead);
- the opt-in storage triggers `ABM.PATH.ENABLE`, `EXP.ROUND.ENABLE`,
  `ENEMY.COLL.ENABLE`, `AIM.FIXED.ENABLE`, and `ABM.OVERLOAD.OFF` — the C
  defaults are the NeoBasic defaults;
- `BLIT.ENABLE` and `HIGS` **are** preserved, with the same semantics.

## Graphics bank and art

Two art sources feed the look:

- **Sprite bank** (`graphics.gfx`, from `gfx_src/make_sprites.py` +
  `makeimg.zip`): the 16×16 sprites — crosshair `$80`, jet `$8E`, saucer
  `$8F`, smart-missile head `$90` (17 sprites, 2432 bytes). The first 14
  sprites are byte-identical to the original bank. The jet and saucer are
  magenta and were measured from the user-provided capture
  `gfx_src/atari000.avi`: the jet flies left-to-right from 0 s (the
  sprite flip handles right-to-left passes), and the saucer is a symmetric
  spoked starburst drifting right-to-left from 15 s. To change the bank,
  edit `make_sprites.py`, re-run it followed by `makeimg`, and copy the
  result into `storage/graphics.gfx`.
- **Ground scene** (bitmap primitives in `render.c`, measured from the
  capture's frame 0 with `gfx_src/cityscan3.py`; capture maps to our
  screen at −8 x, −4 y): a 6-row blue ground band (our rows 206–211, the
  arcade's 210–215), six identical green city skylines (24 px wide, rows
  198–207, sitting on the band), and the central battery as a stepped blue
  dome (30 px, rows 194–205) with a green centre tip and green launcher
  tubes on the band rows. The arcade has no hills and nothing below the
  band, so the .bsc's navy ground fill, orange line and grey ridge are
  gone; the ammo counter sits below the band on black. Destroyed city
  (capture frame 900): a 2×2 green rubble block at the city's left edge
  plus an 8-wide crater notch in the band. The capture never shows a
  destroyed launcher, so the damaged battery is an interpretation in the
  same colours (a low mound, tubes gone). The ground bitmaps are
  documented and changed in `render.c`.

Colours: the arcade's city green (104,123,6) maps to firmware palette
index 10 and its band blue (13,58,115) to index 4 — the closest entries in
the firmware's fixed palette.

## Source layout

| File | Responsibility |
|------|----------------|
| `src/main.c` | Entry point, main loop, wave/game flow, high score, build flags. |
| `include/game.h`, `src/game.c` | Constants, entity structs, shared game state. |
| `src/entities.c`, `include/entities.h` | Enemies, ABMs, explosions, splits, dodge, flyers, smart heads. |
| `src/collide.c`, `include/collide.h` | Explosion-centric collision kernel and hit/impact calls. |
| `src/input.c`, `include/input.h` | Mouse aim, held keys, fire/quit. |
| `src/render.c`, `include/render.h` | Trails, explosions, scenery, status, crosshair, deferred redraw. |
| `src/scenery.c`, `include/scenery.h` | Blitter cache capture/patch and scenery-band restore. |
| `src/ui.c`, `include/ui.h` | Title, wave intro/bonus, game over screens. |
| `src/sounds.c`, `include/sounds.h` | Four-channel Atari-style sound design. |
| `src/neo6502_api.c`, `include/neo6502_api.h` | Typed firmware API wrappers (from the skill starter). |
| `neo6502.cfg` | cc65 linker configuration for the Neo6502 (project root). |
| `build.sh`, `build.ps1`, `build_harness.sh` | Linux/WSL and Windows build + packaging; harness builder (all at the project root). |

The `tests/*test.c` files (and the pixel/cost probes) are standalone verification
harnesses. They are **not** in
the build's source list and cost nothing in `mc.neo`; each has its own
`main()` and is built with `./build_harness.sh <name>` from the project
root (the three flow harnesses pull in `../src/main.c` textually). Results that must survive a screen transition are written under
`storage/`.

| Harness | Verifies |
|---------|----------|
| `abmtest.c`, `exptest.c`, `enetest.c` | ABM, explosion, and enemy kernels against the NeoBasic oracle programs. |
| `redtest.c` | Deferred dynamic redraw. |
| `blittest.c` | Scenery blitter cache and header checks. |
| `flowtest.c` | Title → wave → bonus → game over → high-score save (two scripted runs). |
| `benchtest.c` | Frame cost at the maintained high load (blast ages cycle through the radius sequence so the blast draw path is exercised). |
| `soundtest.c` | Every sound call path leaves the expected queue state. |
| `planetest.c` | Flyer schedule, movement, MIRV drop, kill, and wave accounting. |
| `planeflow.c` | Flyer-aware wave-end gate through the real game flow. |
| `planedrop.c` | Drop reliability with an idle player; logs to `storage/PDROP.LOG`. |
| `smarttest.c` | Smart sprite head tracking, arcade dodge deviation, no trail. |
| `targettest.c` | Arcade target selection and the speed table/full-speed rule: spread, solo city, base-only, 3-city cap, double-ups, per-wave velocities. |
| `expltest.c` | Blast fill/erase: solid octagon disc, exact boundary, shrink erase. |
| `storprobe.c` | Dist/hardware layout: subfolder fopen, chdir, post-chdir bank load. |
| `groundprobe.c` | Ground blast through the real update path: disc painted, shrink erases the outer band, expiry restores band + city. |
| `slotfreeze.c` | Blast round-robin covers all 20 slots (the slots 10-19 freeze regression). |
| `costprobe.c` | Blast update cost and the real pass-budget rotation length. |
| `limittest.c` | Explosion-slot limit: 20 slots live, oldest-slot reuse walks the full current limit. |

## Verification

Use the Windows smoke script for a scripted emulator run and screenshot decode:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -Command "& `
  '.opencode\skills\neo6502-c-programming\scripts\neo_c_smoke.ps1' `
  'mc.neo' -Expect 'MISSILE COMMAND','PRESS Z OR CLICK' -Key z `
  -Fg '255,241,232' -Storage (Join-Path (Get-Location) 'storage')"
```

It starts a fresh emulator, captures the screen, decodes the text, checks the
strings, and writes screenshots/decoded text to its work directory. `-Fg`
matches the emulator's near-white colour 7; without it the decoder reports a
blank screen. Add `-BootDelay 1` if a slow machine needs longer before the
first capture. For a smoke check of a different phase, point `-Expect` at that
harness's rows.

Minimum gate for a code change:

1. `./build.sh` (or `.\build.ps1`) completes with exit code 0.
2. `mc.neo` is newer than the sources and the smoke check passes.
3. In-game regression still shows the title, starts with `Z`, and displays the
   playfield status (`SCORE`, `WAVE`, `HI`, `ABM`, `BASE`, `SPARE`).
4. Checks that depend on runtime state use the harnesses above rather than
   eyeballing a screenshot.

## Known limitations and notes

- Verified on the Windows emulator only; physical-hardware timing and sound are
  unverified.
- The 100 Hz firmware timer is the measurement granularity (1 cs). The frame
  counter was unreliable for burst timing and is not used.
- `neoSpritePos` read in the same frame as `neoSpriteSet` can return `-1,-1`;
  the sprite state commits at render. Later reads are correct.
- The emulator silently ignores sound function 7 and SFX presets `>= 0x14`.
  Do not switch the sound code to them without re-verifying on the target
  firmware.
- Flyer pacing is per rendered frame, not per simulation tick, so heavy scenes
  slow flyers as well as everything else. `FLYER_SPEED` in `game.h` is the one
  tuning constant.
- Art is swappable, but the flyers and smart heads depend on the 17-sprite
  bank; an older 14-sprite `graphics.gfx` will draw the wrong images.

## References

- The retired NeoBasic original (`missile_command.bsc`) — recoverable from
  git history (present through commit `be5ca2f`); historical reference only.
- [`../port-to-c-plan.md`](../port-to-c-plan.md) — phase-by-phase port record,
  measurements, deviations, and verification evidence.
- [`../optimize-plan.md`](../optimize-plan.md) — the NeoBasic optimisation work
  that set the performance baseline.
- `../.opencode/skills/neo6502-c-programming/references/` — toolchain, runtime,
  API, graphics, testing, and pitfalls.
- [Missile Command disassembly (rev 3), Andy McFadden](https://6502disassembly.com/va-missile-command/MissileCommand.html)
  — source of the smart-bomb dodge algorithm.
- Original game by Dave Theurer and Rich Adam, Atari, 1980.
