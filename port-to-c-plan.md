# Missile Command: NeoBasic → C (cc65) Port Plan

> **Status: COMPLETE — and superseded as the source of truth.**  The C
> port (sources `src/`, headers `include/`, harnesses `tests/`) is now
> the project's source of truth; the NeoBasic
> original (`missile_command.bsc`) was retired when the port finished
> and is recoverable from git history (present through commit
> `be5ca2f`).  This document is the port record; `c/` path references
> below are historical (the layout moved to `src/`, `include/`,
> `tests/`, and root build scripts).  Statements below that
> call `missile_command.bsc` "the behavioural source of truth" describe
> the porting phases as they were run, not the current state.

Convert the NeoBasic original (missile_command.bsc, retired; recoverable
from git history) into a C program built with
cc65 and PeteGollan's `Neo6502-programs` runtime, developed and verified in VS
Code on this Windows machine (build in WSL, run in the Windows emulator).

Guides: `.opencode/skills/neo6502-c-programming/references/porting-basic.md`
(mapping table, traps, porting order) and `references/testing.md` (scripted
verification). `missile_command.bsc` remains the behavioural source of truth
throughout; nothing in this plan edits it.

## Why C, and what "done" means

The optimisation plan (`optimize-plan.md`) drove the BASIC build from ~453 cs
down to ~11–17 cs per frame at low/high load. That is still far from a 20 ms
PAL frame: the frame budget, not the algorithms, is now the constraint — the
per-frame cost is BASIC interpretation, dispatch, and API-call overhead.

Success criteria for the C port:

1. **Gameplay parity.** Same rules, pacing, collision radii, wave structure,
   scoring, and controls as the current `.bsc` build, checked side by side.
2. **Frame budget.** Full update + draw completes inside a 20 ms v-blank at
   maximum load (8 enemies / 8 ABMs / 10 explosions), measured with the
   firmware timer, not estimated.
3. **Clean exits.** ESC returns to NeoBASIC; highscore survives via
   `storage/HIGS`.
4. **Every claim verified.** Build exit 0, scripted smoke checks pass, and any
   wrapper not exercised at runtime is labelled UNVERIFIED.

## Invariants

- `missile_command.bsc` stays untouched and runnable while the port proceeds;
  the C build lives in `c/` and is compared against the BASIC build.
- Port one subsystem per phase; never restructure and translate the same code
  in one step.
- Behavioural decisions (radii, speeds, tick logic) are copied literally from
  `.bsc`; changes are made only in a dedicated, measured pass.
- BASIC-only infrastructure (benchmark harness, `PROFILE.*.DAT` writers,
  opt-in storage triggers) is not ported; C replacements are noted per phase.
- Generated artefacts (`.nee`, `.neo`, `.map`, `.o`, `memory.dump`) are never
  committed or hand-edited.

## What is being ported (inventory)

- 63 procedures, main loop at lines 210–321: free-running input poll until the
  next 4 cs tick, then batch 1–4 elapsed ticks (`sim.steps`), update
  explosions → ABMs → enemies with mouse re-reads between passes, deferred
  dynamic redraw, `Draw.Frame()`, wave-end check.
- Entities: 8 enemy slots (kind/target/dodge, 32-vertex trail ring each),
  40 px X-zone buckets (`zone.count`, `zone.item(63)`), 8 ABM slots (8.8
  fixed-point velocity + remainder arrays, launch-time target), 10 explosion
  slots (age/radius, hit²/dodge² thresholds, slot reuse when full), 6 cities +
  1 base (`ground.y = 206`).
- Accepted optimisations that become the **default C path** (no storage
  trigger needed): launch-time fixed-point paths, explosion-centric
  collision, deferred redraw batching, overload guard (`abm.active >= 8`),
  oldest-slot explosion reuse, pixelated explosions, one stored dodge
  direction, 4-turn enemy / 5-turn rotation where it still pays.
- **Zones (`enemy.zone`, `zone.item`)**: a BASIC CPU optimisation for a scan
  that is nearly free in C. Plan: port zone-free (linear 8-slot scans), keep
  the `.bsc` zone logic as reference, add zones back only if the C frame
  budget is ever threatened. This is a deliberate, documented deviation.
- Opt-in `BLIT.ENABLE` scenery cache in graphics RAM page `$90` ($90:4000,
  320×50 strip, header-checked, BASIC-restore fallback near active
  explosions): ported as the default path with the same fallback.
- Input: absolute mouse aim (`mouse.last.x = -1` sentinel), held HID keys
  (`80/79/82/81`, fire `29` = Z), fire debounce (`fire.was`), ESC quit.
- Crosshair is sprite 0 (`image $80 anchor 5` in BASIC → group 6 image `0`,
  anchor 5 in C); everything else is bitmap drawing.
- Files: `storage/HIGS` highscore read/write; `graphics.gfx` loaded via
  `gload` → group 3 function 2 with destination `$FFFF` in C.
- Console/status UI on the 53×30 text grid; graphics text elsewhere.

## Target architecture

```text
c/
  main.c            entry, main loop, wave/game flow, highscore
  game.h            constants, entity structs, shared config, build flags
  entities.c/.h     enemies, ABMs, explosions: spawn/split/dodge/update/fire
  collide.c/.h      explosion-centric enemy collision kernel, hit/impact calls
  input.c/.h        mouse aim, held keys, fire/quit
  render.c/.h       trails, explosions, cities/base/ridge, status, aim, redraw
  scenery.c/.h      blit cache capture/patch, Restore.Scenery.Band
  ui.c/.h           title, wave intro/bonus, game over screens
  neo6502_api.c/.h  copied from the skill starter (typed wrappers)
  neo6502.cfg       copied from the skill starter
  build.sh          multi-source cc65 build + exec.zip packaging (Linux/WSL)
  build.ps1         Windows wrapper (native cl65 or WSL delegation)
  .gitignore        artefacts
.vscode/
  tasks.json        build/run/smoke tasks
  c_cpp_properties.json
```

Entity structs (exactly the BASIC arrays, renamed to C identifiers):

```c
typedef struct {                 /* 8 of these; trail ring replaces vtx/vty */
    int16_t  x, y;               /* fixed-point pixel << 8 in .rx/.ry analog */
    int16_t  vx, vy;             /* 8.8 velocity, computed at spawn */
    int16_t  rx, ry;             /* 8.8 position remainders */
    uint8_t  kind, alive, target, dodgeDir;
    int16_t  lastTick;           /* per-slot catch-up, as in .bsc */
    uint8_t  vtxN;               /* trail ring count */
    int16_t  vtx[32], vty[32];
    /* drawnx/drawny/last for incremental head drawing */
} Enemy;

typedef struct { ... } Abm;      /* 8 slots: x,y,vx,vy,rx,ry,tx,ty,... */
typedef struct { ... } Explosion;/* 10 slots: x,y,age,radius,hit2,dodge2,... */
```

All state is file-scope static (no heap, no large stack arrays). Budget check:
8×(32×4 B trails) + 8×~24 B + 10×~24 B + constants ≈ 1.5 KB — trivial against
the $EE00-byte RAM region; the 1 KB stack only has to hold call frames (keep
`--static-locals` from the starter build; the code has no recursion).

## Phase 0 — Toolchain and VS Code wiring

Goal: one keystroke builds `mc.neo`, one runs it, one runs the smoke check.

1. Vendor the runtime so Windows paths work for both the build and
   IntelliSense:
   `powershell ... setup-upstream.ps1` → clones into
   `.opencode/skills/neo6502-c-programming/vendor/Neo6502-programs`
   (the script's default destination). cc65 stays in WSL
   (`/tmp/neocskill/cc65/bin`; consider moving to `~/cc65` for permanence).
2. Create `c/build.sh` from the starter's, extended to a source list
   (`main.c entities.c collide.c input.c render.c scenery.c ui.c
   neo6502_api.c`) with the same flags
   (`--static-locals -t none -C neo6502.cfg -O --cpu 65c02`, both `--lib-path`s,
   `-m mc.map`) and `exec.zip` packaging to `mc.neo`. Keep `NEO_C_ROOT`
   discovery; the vendor path becomes the first candidate.
3. Create `c/build.ps1` (copy of starter's, same source list), so VS Code can
   stay on Windows PowerShell.
4. `.vscode/tasks.json` (PowerShell runner on Windows):

   | Task | Command | Notes |
   |---|---|---|
   | `C: build` (default, group build) | `build.ps1` in `c/` | problemMatcher below |
   | `C: run emulator` | `& T:\bobwi\Projects\neo6502\neo.exe c\mc.neo` | fresh process each run |
   | `C: smoke` | `neo_c_smoke.ps1 c\mc.neo -Expect ...` | per-phase expectations |
   | `BASIC: check+tokenise` | existing `build.sh` | unchanged |
   | `BASIC: run` | `neo.exe missile_command.bas@page exec` | side-by-side reference |

   cc65 problem matcher (`file(line): Error: msg` — confirm against your
   build's output on first use):

   ```json
   "problemMatcher": { "owner": "cc65", "fileLocation": ["relative", "${workspaceFolder}/c"],
     "pattern": [{ "regexp": "^(.*):(\\d+):\\s+(Error|Warning):\\s+(.*)$",
                   "file": 1, "line": 2, "severity": 3, "message": 4 }] }
   ```

5. `.vscode/c_cpp_properties.json`: `includePath` =
   `c/`, `.../vendor/Neo6502-programs/Neo6502inc`; `intelliSenseMode:
   gcc-x86`; define `__fastcall__=` (cc65 keyword, unknown to IntelliSense).
   IntelliSense is a courtesy — the compiler is the authority.
6. Sanity gate: starter-style hello program in `c/` builds, runs, exits to
   BASIC, smoke passes — before any game code exists.

## Phase 1 — Verify the load-bearing UNVERIFIED wrappers — **DONE**

Result (`c/wraptest.c`, asserted via `neo_c_smoke.ps1` with `-Storage` pointed
at the repo `storage/` so `graphics.gfx` and the stdio test file resolve):

| Call path | Result |
|---|---|
| `graphics.gfx` load (group 3 fn 2, dest `$FFFF`) | `T1 GFXLOAD ERR=0` |
| `neoDrawImage` + `neoReadPixel` | `T2 PX=7,1` — exact expected colours from the bank |
| `neoSpriteSet`/`neoSpritePos` | `T3 SPRPOS=160,120` |
| `neoSpriteCollision` (5 px, radius 6) | `T4 COLL=1`; after hide `T5 COLL=0` |
| `neoMousePresent`/`State` | `MOUSEP=1`; injected move → `T11 MOUSE XY=145,177`; click → `T12 MBTN=1` |
| `neoKeyStatus(LEFT)` | injected arrow → `T10 KEYLEFT OK` |
| `neoBlitSimple` + busy poll | `T7 BLITSIM OK E=0` (CPU → `$90` → CPU round trip) |
| `neoBlitComplex` 4x8 descriptor, stride | `T8 BLITCPX OK E=0` |
| stdio round trip | `T9 FILE=4242`, file removed |

Every wrapper behaved correctly — the three initial failures were test-tooling
issues, now fixed and recorded in the skill: (1) the graphics-bank header is
`[1]`=tiles, `[2]`=16x16 sprites, `[3]`=32x32 sprites, so the crosshair is
16x16 sprite 0 drawn as image `$80` (not tile 0); (2) Windows arrow keys need
the extended-key bit on `WM_KEYDOWN`; (3) mouse injection needed
`-MouseMove`/`-MouseClick`/`-PostKey` support in the smoke script. The harness
is kept as a regression tool until the Phase 9 cleanup.

## Phase 2 — Skeleton and the simulation clock — **DONE**

- Main loop ported from `.bsc` lines 210-321 into `c/main.c`: free-running
  poll (ESC via the ASCII queue, `.bsc` `inkey$()`/`chr$(27)`) until
  `now - sim.last >= 4`, tick batching clamped 1..4, unsigned-safe resync
  when more than 40 cs behind, parity/turn/turn5 rotation, update passes
  with `sim.end` deadlines, deferred-redraw flag, wave-end stub, draw stub.
  `exp.round.set` is kept distinct from `sim.turn5` as in `.bsc`.
- `MC_PROFILE` build (`MC_PROFILE=1` env adds `-DMC_PROFILE`, VS Code task
  `C: build (MC_PROFILE)`) reproduces `.bsc` `Flush.Profile`: per-pass and
  frame timing at 100 Hz, flushed to `storage/PROFILE.DAT` every 500 cs and
  at exit.
- Verified: smoke asserts the banner and `Console: 53x30`; ESC returns to
  NeoBASIC (`-Keys` required — without the emulator's `keys` loader argument
  a bare ESC exits the emulator; recorded in the skill); `MC_PROFILE` run
  wrote `FRAME.COUNT 89` (~89 timer-paced frames before ESC), proving
  `neoGetTimer32`, the 4 cs tick, batching, and both flush paths.
- Map: `STARTUP` at `$0800`, `__STACKSIZE__` `$0400`.

## Phase 3 — Static scene — **DONE**

- `render.c` ports `Draw.Background`, `Ridge.Segment`/`Draw.Ridge` (clipped
  restore path), `Draw.City`, `Refresh.Cities`, `Draw.Base`, `Draw.Status`,
  `Draw.Ammo.Dots`, `Draw.Aim` (sprite blink `$80`/`$81`), `Init.Sprites`,
  `Begin.Playfield` (including the verified `$80:60800 -> $90:$4000`
  cache capture guarded by the `BLIT.ENABLE` probe — `Blit.Cache.Patch`
  stays a stub for Phase 7), and `render_load_bank` (the `gload`
  equivalent). `ui.c` ports `Show.Wave.Intro`. `game.c/h` hold the shared
  `.bsc` state; `Start.Game`/`Start.Wave` init is ported (spawn pacing
  fields ready for Phase 5).
- Every primitive sets colour and solid explicitly, mirroring the per-
  statement `ink`/`solid` modifiers.
- cc65 has no `access()`; the `BLIT.ENABLE` probe uses `fopen`.
- **Verified** (`MC_DEBUG` build, asserted via smoke with the decoder's
  `-Fg 255,241,232` because the game uses `ink 7`): 13 pixel probes match
  the `.bsc`-computed expectations exactly — `GROUND=4 GTOP=11 RIDGE=9`,
  city body/window/roof/antenna `4/3/11/6`, base `3/7/4`, ammo `3/4` —
  plus `AIM=160,110`, `BLIT=1 E=0`, and the status text. The fixed probe
  at `(15,199)` accounts for the firmware's EFLA line rasterizer (FP
  rounding steps y at x=11, not x=10).
- Two porting bugs found and fixed by the probes: the ridge lines were
  drawn without re-setting ink 9 (colour leaked from the ground line), and
  the debug probe text wrapped through the status cells.
- **Visual side-by-side** against `missile_command.bas@page exec keys`
  (scripted via the smoke script's new `-ExtraArgs`): wave-intro and
  playfield screens match — ridge silhouette, city footprints, base,
  dots, status layout, crosshair sprite and blink. Known differences:
  `HI 0` vs the real `HIGS` value (highscore load is Phase 8), crosshair
  position on the intro (the BASIC title aims at the live cursor;
  `.bsc Read.Mouse` moves the aim on any mouse change — the `-1`
  sentinel makes the first sample count, it does not skip it), and no
  enemies in the C build yet (Phase 5).

## Phase 4 — Input — **DONE**

- `input.c` ports `Read.Mouse` (absolute aim on any mouse change, clamped,
  repaint on move), `Move.Aim` (default direct path: `dx*aim.speed*ticks`
  with the 10 cs pause cap; the 8.8 fractional variant was opt-in Stage 5
  and was never accepted, so it is not ported), `Poll.Fire` (fire edge +
  buffered z/Z counting, max 3 per poll, ESC via the queue), and
  `Read.Movement` (held HID keys, later key of an axis wins). `Fire.ABM`
  is a counted stub (overload guard and launch land with Phase 5).
- Poll positions match `.bsc` exactly: mouse re-reads between update
  passes, full fire poll after the tick batch and after draw.
- Boot: `last.move = time()` init added (`.bsc` line 30).
- **Verified** with the `MC_DEBUG` aim/sprite/fire readout at a fixed cell:
  - Held-key pacing is exact: holding right 1.2 s moved x by 240 px
    (2 px/cs x elapsed cs), then the down hold clamped y at 185 —
    `AIM=248,185 S=248,185 E=0`.
  - The x-min clamp and the mouse snap were exercised by the idle-mouse
    first sample: aim snaps to the clamped mouse position `(8,8)` — this
    matches `.bsc` (`Read.Mouse`'s -1 sentinel makes the first sample
    count; it does not skip it).
  - Fire counting: 3 z-taps + 1 injected click produced exactly `F=4`
    (edge dedupe + buffered queue, no double-fire).
  - Sprite follows the aim: `S=` readback equals `AIM=` in every run, and
    pixel probes confirmed the crosshair renders at the new position with
    the old position cleanly erased (sprites are XOR-drawn; erase = XOR).
  - Exact mouse coordinates are intentionally not asserted: the emulator
    samples the real cursor (`HWUpdateMouse`), so injected moves race live
    cursor events (recorded in the skill pitfalls).

## Phase 5a — Fire.ABM + Update.ABMs — **DONE**

- Arithmetic semantics pinned to the interpreter/firmware sources: BASIC
  `int()` is **floor** (maths function 17 is literally `floor()`), `\` is
  C truncating division (group 4 function 4), and `%` is abs-modulus.
- `entities.c` ports `Fire.ABM` (overload guard default-on with limit 8,
  `enemy.n = 0` rejection, ammo/refill), `Update.ABMs` (4 alternating
  slots per frame via turn/parity, `steps` clamp 1..4, 8.8 motion with
  sign-preserving remainders, the segment-projection target test with
  ±6 y-window and radius² ≤ 36, trail drawing with the y ≥ 20 clip,
  per-slot mouse re-read, pass deadline), `Create.Explosion` (allocate or
  reuse-oldest by `exp.order`, full state init), `Clear.ABM.Trail`,
  `Park.ABM`, `Request.Redraw`; `scenery.c` ports the real
  `Restore.Scenery.Band` (blit branch with the low-explosion guard plus
  the BASIC redraw fallback). The launch velocity reproduces the .bsc
  float path with `d` as a round-to-nearest 8.8 fixed point
  (`isqrt_near(len2 << 16)`), plain 32-bit division, and explicit floor
  correction for negative quotients. The fixed-crossing shortcut was
  opt-in Stage 2 and is not ported (the segment fallback is the .bsc
  default).
- **Parity harness**: `c/abmtest.c` (8 seeded targets through the real
  fire/update paths, all text printed after the run) vs `abmref.bsc`, a
  .bsc oracle mirroring the same kernel with the interpreter's own
  arithmetic. Every line matches exactly: 8 launch velocities (including
  two knife-edge cases within 0.0002 of an integer - fixed by
  round-to-nearest d), all position checkpoints at frames 2/4/6/8/10,
  arrival frames and their processing order, and active counts. The only
  diffs are the N-row explosion counts, which are expected (the C
  harness creates real explosions; the oracle does not).
- In-game: firing with zero enemies is blocked by the guard - correct
  .bsc behaviour while `Spawn.Enemy` is still stubbed (5c); the Phase 4
  `F=4` run already verified the input path.
- Tooling notes: cc65 was rebuilt at `~/cc65` (V2.19 Git 0264732, same
  version) after /tmp was wiped; the C harness needed `g_ammoBase` set
  (Start.Wave normally does it); cc65 `unsigned int` is 16-bit so
  `1u << 30` had to become `1UL << 30`.

## Phase 5b — Explosions — **DONE**

- `entities.c` ports `Update.Explosions` (the .bsc default five-parity
  schedule: 5 slots/frame via turn5/parity over all 10 slots, steps clamp
  1..4, radius growth `4+age` then `14-(age-10)*5\9` floor-clamped, hit/
  dodge thresholds `radius+3` / `radius+10` squared, death at age > 36
  with `Clear.Explosion.Area` + `Park.Explosion`, staged
  draw/clear-frame updates, the `base.hit.timer` countdown), the real
  `Clear.Explosion.Area` (20-box then the ABM-trail union for `hast`
  blasts, scenery restore, redraw request), `Clear.Explosion.Frame`
  (verbatim, including the stale-`drawn` shrink semantics: the rect
  branch does not resync `exp.drawn`), `Explosion.Hit.Enemies` (X-range
  reject then squared distance; the ground-level skip with the benchmark
  bypass left unported), and a `Destroy.Enemy` stub (alive flag +
  `enemy.n`; full side effects incl. the chain explosion are 5c, and the
  parity oracle stubs identically). The round-robin branch was opt-in
  Stage 3 and is not ported.
- `render.c` ports the pixelated `Draw.Explosion` (two ink-14 solid
  boxes, wide-short then tall-narrow, screen-clipped, `status.dirty`
  when the band reaches the status rows, `drawn = stage`).
- **Parity**: `c/exptest.c` (3 explosions incl. a ground-level one and a
  right-edge clip case; 7 enemies with two exact-boundary `d2 == h2`
  cases and one inside the skip radius) vs `expref.bsc`. **Zero diff
  lines** across 24 frames: ages/radii/drawn-staleness/alive at every
  even frame, the kill set (f2: 0,1,3; f4: 4,6 - both exact boundaries),
  death frames on the odd/even slot cadence (19/20), and active counts.
  Oracle-side fixes recorded: the five-parity schedule indexes all 10
  slots (`dim(9)`, not 3), BASIC `true` prints as -1, and the oracle
  needed `.bsc`'s `Park.Explosion` on death - the C side needed nothing.
- Regression: default build smoke (status text + ESC to NeoBASIC)
  passes; `build.sh` now exports `CC65_INC`/`CA65_INC` when cl65 comes
  from a PREFIX-installed tree (~/cc65), which had broken the default
  build at the ca65 macpack stage.

## Phase 5c — Enemies and side effects — **DONE**

- `entities.c` ports `Spawn.Enemy` (split into the deterministic
  `entities_spawn_enemy_at` body plus a rand wrapper that is not
  parity-compared), `Setup.Enemy.Slot` launch math (wave speed
  `int((0.9+wave*0.12)*256)` expressed exactly as `(90+12w)*64/25`,
  capped 819; velocities through the verified `scaled_floor`/`sqrt8_8`),
  `Add.Enemy.Vertex` (dedupe + frozen 32-entry ring), `Split.Enemy`
  (MIRV: 3 children at the parent's position, targets
  `(target+1+2c)%7` with the dead-city fallback), `Dodge.Enemy` (the
  .bsc default reverse-in-band; the one-direction kernel was opt-in
  Stage 4 and is not ported), `Update.Enemies` (4-slot rotation, steps
  clamp, 8.8 motion, x-bounces at 4/316 with vertex recording, ground
  impact, trail colours by kind, the MIRV gate, no sim.end gate),
  `Clear.Enemy.Trail` (vertex-ring bounding box), and the full
  `Destroy.Enemy`/`Impact.Enemy`/`Destroy.City`/`Hit.Base`/
  `Check.Cities`/`Award.Bonus.Cities` side effects including the chain
  explosion and spare-city rebuild. Zones remain unported
  (`Add/Remove.Enemy` reduce to the `enemy.n` count).
- **Parity**: `c/enetest.c` (4 seeded enemies incl. a smart one; two
  scripted explosions; wave 12 so the MIRV split and impacts land
  inside 48 frames) vs `eneref.bsc`, a full-kernel BASIC oracle (enemy
  pass + explosion pass + all side effects). **Zero diff lines**: seed
  velocities, checkpoint positions/velocities/vertex counts at f16/32/48
  (including the smart enemy's dodge + wall-bounce trajectory through
  the re-seeded slot), and the event stream
  `23K2 23S1 26K3 45I1 46I4 46I0` in identical order (kill, split,
  explosion kill, three impacts).
- Debug plumbing added: `g_dbgEvents` (MC_DEBUG event stream recorded by
  destroy/impact/split, printed by harnesses) - snapshots cannot see a
  death and a split-birth in the same slot within one frame, which e2's
  fate demonstrated.
- BASIC-runtime traps discovered (recorded in the skill):
  **procedures have global variables unless `local` is declared** (the
  oracle's procs clobbered the frame loop until locals were added - the
  .bsc declares local everywhere for exactly this reason); `^` (power)
  with a negative base raises Out Of Range on this emulator (the .bsc
  always multiplies); NeoBasic proc locals were the root cause of three
  successive "moves" of an oracle crash.
- Harness bugs found and fixed: `g_cityAlive` was never initialised
  (Start.Wave does it in the game), so all split children fell back to
  the base; `entities.c` needed stdio/string includes for the debug
  stream; `isqrt_near(len2 << 16)` overflowed uint32 for enemy launches
  (len2 up to ~123k) and was replaced by the two-step `sqrt8_8`
  (d0 = isqrt(len2), fraction r*256/(2*d0)) with equivalent precision.
- In-game: the C build now spawns enemies, draws their trails, and runs
  the full simulation loop (screenshot verified); regression smoke
  (status text + ESC to NeoBASIC) passes.
- Oracle coverage note: the parity horizon is 48 frames; the C's own
  longer runs (96 frames) additionally exercise late wall bounces and
  impacts, which are verbatim ports of the same blocks but lack
  oracle-compared checkpoints.

## Phase 6 — Rendering and deferred repaints — **DONE**

- `render.c` ports `Draw.Enemy.Trail` (the polyline from the spawn point
  through the bend ring to the current position, per-kind colours) and
  the real `Redraw.Dynamic` (repaint every live ABM trail, enemy trail
  and explosion; per-slot mouse re-reads; `ammo.drawn = -1` to force the
  dots to redraw). `Draw.Trail.Segment`, `Draw.Frame`, `Draw.Aim`,
  `Clear.Enemy.Trail`, `Clear.ABM.Trail` and the defer/pending wiring
  already landed in Phases 2-5.
- **Verified** (`c/redtest.c`, pixel probes asserted via smoke): the
  real chain - explosion kills an enemy during a deferred pass, the
  trail clear requests a repaint, the flush repaints the surviving ABM
  trail through the cleared band (`P1=3` at a pixel the clear wiped),
  the dead enemy's trail stays cleared (`P2=0`), the explosion renders
  (`P4=14`), and `ammo.drawn` is flagged (`A-1`). Probe positions derive
  from the .bsc semantics (EFLA line placement, trail bbox).
- No .bsc oracle for this phase: BASIC cannot read the framebuffer, so
  the gate is .bsc-derived pixel probes (as in Phase 3) plus visual
  comparison.
- In-game: deferred repaints live during play; firing consumes ammo
  (`ABM 30 -> 29, BASE 10 -> 9` asserted); enemy trails, blasts, cities
  and status all render (screenshot vs the BASIC build's known
  layout). Known decode artifact recorded in the skill: the crosshair
  sprite occludes console glyphs near the aim point with blink-phase
  flakiness.

## Phase 7 — Scenery blitter cache — **DONE**

- `scenery.c` completes the cache: `scenery_blit_wait` (.bsc `Blit.Wait`:
  acceptance poll, busy query, DERROR check, loop until idle),
  `scenery_blit_simple` (.bsc `Blit.Simple`: fatal on DERROR - the .bsc
  prints `BLITTER ERROR n` and ends; the C ports that via `exit(0)`
  instead of the earlier silent `g_blitErr`), `scenery_capture`
  (Begin.Playfield's capture), the real `scenery_patch_city` (.bsc
  `Blit.Cache.Patch`: zeroes the 24-byte descriptor area, builds src
  (video row 194, stride 320, h 20, w 17) and dst ($90:$4000+1280+x)
  descriptors, and issues the COMPLEX blit - group 12 function 3 - the
  same call shape the .bsc uses), and `scenery_blit_header_check`
  (.bsc lines 76-85: copies the bank header via a 4-byte blit and
  validates flag byte 1 and end = 256+(tiles+spr16)*128+spr32*512 <=
  $4000, printing `BLITTER: GRAPHICS MEMORY IN USE` and exiting
  otherwise). `Restore.Scenery.Band`'s blit branch now goes through
  `scenery_blit_simple`.
- Boot order matches .bsc: gload, BLIT.ENABLE probe, header check,
  then the game. Our graphics.gfx (tiles 0, spr16 14, spr32 0) passes:
  end = 2048 <= $4000.
- **Verified** (`c/blittest.c`, eleven pixel probes asserted via smoke,
  all .bsc-derived values): playfield + capture; destroy city 2's
  pixels, repaint, patch; wipe the whole band, restore via the blit
  branch - city 2's body comes back from the PATCHED cache region
  (P1=4), everything else from the pristine capture (P2-P6); then a
  live low explosion forces the BASIC fallback branch and every probe
  matches again (Q1-Q5). The complex blit is exercised exactly where
  the .bsc uses it.
- In-game regression: status + ESC to NeoBASIC passes with the cache
  active (capture/patch/restore run during normal play).

## Phase 8 — Game flow — **DONE**

- `ui.c` ports the real screens: `Show.Title` (level-triggered fire/click
  exit, one queued key per pass with ESC setting quit, movement keys aim
  via `Read.Movement`, `wait 3` pacing), `Show.Wave.Bonus` (180 cs
  summary; the .bsc's `wave-1` quirk is faithful - the first wave
  clears as `WAVE 0 CLEARED`), `Show.Game.Over` (fire restarts, ESC
  leaves the screen only). `Show.Wave.Intro` landed in Phase 3.
- `main.c` ports `Check.Wave.End`/`End.Wave` (spawned/resolved gate;
  bonus `(ammo)*5 + alive*100` x multiplier; `Award.Bonus.Cities`
  made public for it), the highscore load/save (`storage/HIGS` as a
  text number via fopen - the .bsc's `input #`/`print #` format), the
  ESC-on-title exit (.bsc lines 199-202), and the boot-order highscore
  load before the title.
- **Verified** (`c/flowtest.c`, which includes main.c to drive the real
  statics, two scripted runs):
  - Run 1 (single z): title exits, wave 1 plays, forced wave-end shows
    the bonus screen - `BONUS 750` / `CITIES SAVED 6` / `WAVE 0
    CLEARED` asserted (the bonus math (10+20)*5+6*100 x1 = 750
    hand-checked against .bsc lines 2143-2144).
  - Run 2 (z,z spaced 5 s): end-to-end - title, wave, wave-end, wave 2
    (city persistence `AL=6`, ammo reset `AM=10/20`), six city impacts
    via the real `Impact.Enemy` chain, `GO=1`, the game-over screen
    (`GAME OVER` / `FINAL SCORE 750`), and the highscore save firing
    (`HIGS` = the new score on disk).
  - Harness bugs found and fixed during verification: the flowtest
    initially advanced only the even-parity slot rotation (three
    `update_enemies` calls without turn/parity/clock updates processed
    just 4 of 6 seeded enemies), and its highscore was pre-cleared
    after the load so the save path would fire.
- Highscore file note: the flowtest's save test overwrote the user's
  `storage/HIGS`; restored as text `17010`, a format both the .bsc
  (`input #`) and the C (`fgets`/`atoi`) read. Going forward both
  builds write text numbers, so the formats stay compatible.

- `## Phase 9 - Measurement, cleanup, final regression - **DONE**

- **Frame-cost measurement** (c/benchtest.c): 64 full update+draw
  cycles at the maintained 8/8/5 high load (the .bsc density-profile
  load) timed by the 100 Hz timer: **627 cs for 64 cycles = 9.79 cs per
  cycle**. The .bsc high-load frame was 16.35 cs covering half the
  slots per pass (a full sweep is ~33 cs), so the C build is ~3.3x
  faster per full sweep including the draw. The remaining cost is
  dominated by per-API-transaction latency (~2 cs each, ~40 draw
  transactions per cycle) - firmware overhead shared by both builds;
  going faster would mean fewer API calls, not faster code. The
  earlier empty-load profile (FRAME.CS 0) showed the empty frame fits
  under the timer resolution. The frame counter (group 5 fn 37) proved
  unreliable as a burst timer in the emulator and was dropped from the
  measurement (it stays on the skill's unverified list for timing use).
- **Opt-in trigger fates**: BLIT.ENABLE and HIGS preserved (same
  semantics; the storage files are committed/ignored respectively);
  ABM.PATH.ENABLE, EXP.ROUND.ENABLE, ENEMY.COLL.ENABLE,
  AIM.FIXED.ENABLE and ABM.OVERLOAD.OFF deliberately not ported (the C
  defaults are the .bsc default paths; g_expRoundEnabled/Set scaffolding
  exists but is inert); PROFILE.ENABLE became the compile-time
  MC_PROFILE; the .bsc benchmark triggers became the throwaway
  harnesses.
- **Cleanup**: wraptest.c (the Phase 1 wrapper gate, superseded by the
  runtime-proven wrappers) deleted; the parity/phase harnesses
  (abmtest, exptest, enetest, redtest, blittest, flowtest, benchtest)
  kept as the project's regression suite - they are not in the build's
  SOURCES list and cost nothing in the shipped binary. Each is a
  standalone main(); build them by swapping the SOURCES list entry.
- **Skill docs updated**: NeoBasic proc-variables-are-global trap, the
  ^ negative-base Out Of Range, str$ float padding, and the
  include-main.c statics pattern in the C skill's testing notes.
- **Final regression**: title -> wave -> ESC flow asserted (title
  texts including the loaded `HIGH SCORE 17010` from the restored
  text-format HIGS, then the full playfield status after one z press).
- **Footprint**: mc.neo = 33,634 bytes; BSS ends at $8B4E of the
  $0800-$F5FF RAM region with the 1 KB stack intact - ~45 KB of RAM
  headroom.

## Phase 10 - Sound (Atari-style enhancement) - **DONE**

Deliberate enhancement beyond .bsc parity (the .bsc game is silent).

- **New module c/sounds.c** (+ header, wired into build SOURCES):
  - ch0 enemy-missile fall whistle: queued falling square tone
    (1100 Hz, slide -11 Hz per cs) that wraps through the
    engine 100..1200 Hz window, repeating like the arcade siren;
    duration approximates remaining flight time ((GROUND_Y+6)*1024/vy
    cs, vy>0 in 8.8), channel reset first so the newest fall wins.
  - ch1 ABM launch: rising tone 150->~870 Hz over 12 cs.
  - ch2/3 detonations: alternating 110 Hz square rumbles (12 cs) so
    two overlapping booms do not cut each other off.
  - ch3 impacts: built-in EXPL_LONG preset; wave-start rising jingle
    and game-over falling jingle (three queued notes each).
  - game_start() resets all channels; wave_start/game_over jingles
    wired at the .bsc flow points; create_explosion/impact_enemy/
    fire/spawn/split wired in entities.c.
- **Verified by c/soundtest.c** (smoke-asserted J=3 L=1 F=1 X=1,3
  I=1 R=0 DONE): every call path leaves the expected queue state.
- **Fire-failure tweet (playtest follow-up)**: a fire press that
  cannot launch now plays a "tweet tweet" double chirp on channel 1
  (sfx_fire_fail) - both the no-free-slot case (all 8 ABMs in flight)
  and the out-of-ammo case, queued through the real
  entities_fire_abm failure paths.  Two 5 cs notes falling
  1100 -> ~860 Hz; the second restarts at 1100 so it reads as a
  distinct chirp.  Channel 1 carries launch sounds only, so the tweets
  append without a channel reset (a reset would cut a decaying launch
  whoosh).  soundtest rows T=2 (no ammo) and Q=2 (slots full) assert
  two queued notes on each failure path.
- **Firmware sound facts learned (verified at runtime, now in the C
  skill pitfalls)**:
  - Group 8 fn 7 (queue with waveform type + volume) is *silently
    ignored* by this emulator build: no queue entry, no DERROR. Use
    fn 4 (plain queue) unless the firmware is known to support it.
  - Built-in SFX presets >= 0x14 (EXPL_MEDIUM/SHORT, LASER_*) are
    rejected by this build: PlaySound leaves the queue empty. Only
    presets 0x00..0x13 work; EXPL_LONG (0x13) is a single note.
  - PlaySound/QueueSound *append* to a channel queue; they do not
    clear it. neoResetChannel (fn 2) clears one channel; use it
    before replacing a channel's sound.
  - neoSoundStatus (fn 6) returns the queued-note count (a
    time-dependent value while notes decay).
  - The engine wraps slide frequency through 100..1200 Hz, so a
    sustained slide tone repeats - ideal for the fall siren.

## Phase 11 - Jet and saucer (Atari-arcade enhancement) - **DONE**

Deliberate enhancement beyond .bsc parity (the .bsc has no flyers),
per the user request: a jet bomber and a flying saucer cross the sky
and each drops one MIRV at a random point if not shot down first.

- **Behaviour** (c/entities.c flyers block + game.h state):
  - From wave 2, each wave schedules a jet (50% chance) and a saucer
    (25%); both spawn after a random 20-120-cycle (jet) / 30-160-cycle
    (saucer) delay - brought forward after playtest feedback - at a
    random altitude (jet y 56-79 below, saucer y 26-37 above), random
    direction, random drop point x 40-279.
  - They move 1.5 px per update cycle (8.8 remainder accumulate;
    FLYER_SPEED 384), slowed 25% from the original 2 px after
    playtest feedback; off-screen exits despawn.  Crossing dropX
    releases one kind-0 MIRV enemy at the flyer position (reusing
    spawn_enemy_at + the proven wave-2 split path), counted in
    g_wavePlaneSpawned.  If all 8 enemy slots are busy at the drop
    moment the drop point re-aims 24 px further along the flight path
    and retries - a busy board no longer costs the drop.
  - Kill: same blast radius as enemies (explosion_hit_enemies), score
    100 x multiplier, chain explosion, bonus-city award, sprite hide.
  - Wave-end gate extended twice after playtest feedback: (1) a
    dropped MIRV must resolve - resolved >= total + splitSpawned +
    planeSpawned; (2) a flyer blocks the wave end while it is *alive
    or still scheduled* (pending spawn delay), so the wave can never
    finish under an active flyer and a scheduled flyer always gets
    its pass even if the missiles resolve first.  Flyers themselves
    are not wave obligations.
- **Rendering**: firmware sprites (slots 1 and 2, images \/\),
  added to the bank via gfx_src/make_sprites.py (16 sprites, 2304
  bytes; the first 14 sprites are byte-identical, only the count byte
  changed).  The sprite flip parameter is verified: the jet faces its
  direction of travel (screenshot probe).  Sprites avoid all deferred-
  repaint bookkeeping - the firmware composites them.
- **Verified**:
  - c/planetest.c (smoke-asserted S1=1 MV=-10 DR=1 EN=1 KS=250 W2=1
    POSE DONE): schedule->spawn, movement, MIRV drop (one kind-0
    enemy), blast kill (+100x2 flyer, +50 the just-dropped MIRV caught
    in the same blast), wave accounting, and the posed screenshot
    showing both sprites with the jet flipped to face left.
  - c/planeflow.c (results file, screen transitions wipe the console):
    through the REAL game_check_wave_end - W1=2 (wave end -> wave 2),
    H=1 (held while the MIRV was pending), H2=1 (still held with the
    MIRV resolved but a flyer alive - the playtest bug), W2=3 (ended
    after the flyer left).
  - In-game regression: title -> z -> wave-1 playfield unchanged.
  - c/planedrop.c (drop-reliability proof after a playtest report of
    never seeing a MIRV spawn): drives the REAL flow with an idle
    player (include-main pattern, no ABMs) and logs every flyer event
    to storage/PDROP.LOG.  Observed run: wave 2 rolled no flyer
    (chances are per-wave), wave 3's jet spawned at x=8, dropped its
    MIRV at x=86,y=79 (ok=1) and exited at x=329; wave 4 reached.
    Together with the H2 gate fix this explains the report: in the
    pre-fix build a wave could end while a flyer was still *pending
    its spawn delay*, so the flyer often never appeared at all - and
    wave 1 has no flyers by design (wave >= 2).
- **Harness lessons**: cc65 needs forward declarations for statics
  used earlier (flyer_kill); g_sim.end must be disarmed in any harness
  calling entities_update_explosions directly (deadline 0 breaks out
  immediately); console prints do not survive wave transitions -
  results files in storage/ are the robust channel.
- **Smart missile sprite head (playtest follow-up)**: the arcade's
  smart missile is a magenta downward half-diamond (pixel shape
  measured from the user's capture at ~35 s: 10 wide tapering 6, 2).
  Added as bank image $90 (17 sprites now, 2432 bytes; the first 16
  are byte-identical, only the count byte changed).  The .bsc
  optimization had replaced the old sprite version's head with a
  plain line; the C port keeps the trail line and rides sprite slot
  3+n (firmware supports 128 slots) over the moving head, hiding it
  in park_enemy and at wave start.  Verified by c/smarttest.c
  (sprite position readback tracks the head over 8 updates:
  P1=152,86) and the posed screenshot showing the half-diamond on
  the trail tip.
  - Quirk learned: neoSpritePos read back in the SAME frame as the
    sprite set returns -1,-1 (the sprite state commits at frame
    render); later reads are correct.
- **Smart bomb dodge ported from the ORIGINAL ARCADE (playtest
  follow-up)**: the user pointed at
  6502disassembly.com/va-missile-command (rev 3, $630d-$64cf) for the
  turn limits; the .bsc-derived "reverse vx on danger tick" dodge is
  replaced by the arcade algorithm, verbatim tables included:
  - 16-direction movement in 22.5-degree cos/sin steps (exact 8.8
    increments 0/.383/.703/.922/1.0), arcade Y-up convention, Y-flipped
    at application (our Y grows downward).
  - Proximity: 8 peek points on the arcade's diamond (radius 6-8 px),
    here tested geometrically against the explosion slots' drawn discs
    (the arcade peeks framebuffer pixels; that also false-positives on
    missile heads and the ABM target 'X' - not ported, documented).
  - Desired direction: slope band of the direct path to the target
    (thresholds .198/.669/1.497/5.024), sign quadrant (down-right =
    12-band, down-left = 4+band, vertical = 8).
  - Evade: quadrant-mask probe +/-9 angles from the desired direction
    (evade_mask_tbl), then the single-bit fallback +/-4 in 8-dir
    space, then direct move.  Surrounded (0xff) = run for it.
  - Wave < 9: the "explosion above" bit is forced, so bombs never
    dodge upward (arcade $6327-$6331).
  - No-dodge bands: within 8 px of the screen sides, 25 px of the top,
    45 px of the ground (scaled from the arcade's 256x231).
  - The evade step replaces the velocity movement for one update
    batch (1-4 ticks) and re-aims next batch; vx/vy are never
    reversed, so bombs return to their direct path after dodging -
    the .bsc's permanent reversal is gone.
  - Smart bombs also paint NO trail now (arcade shows only the
    half-diamond marker): the trail line and the wall-bounce trail
    vertices are skipped for kind 2.
    - Playtest follow-up: the first pass missed the FULL-POLYLINE
      repaint path (Redraw.Dynamic -> render_draw_enemy_trail), so
      smart bombs grew trails again whenever an explosion or clear
      crossed them - constant in busy later waves, which is how the
      user saw trails past wave 9.  render_draw_enemy_trail now
      returns early for kind 2 (the only caller is Redraw.Dynamic;
      the three trail-segment call sites are the ABM flight, the
      kind!=2 incremental segment, and this polyline).
    - Verified by c/smarttest.c phase D (RD row): a row scan across
      the mid path after a full render_redraw_dynamic finds 0
      trail-colour pixels with the fix, 1 without (reproduced first).
  - Verified by c/smarttest.c: sprite tracking (P1=152,86), dodge
    deviation from the velocity step under a planted explosion
    (ST=-4,0 vs straight (-1,4) - a sideways evade, DODGE=1), and
    trail-free pixel probes along the travelled path (RB0-4=00, the
    RB5=0E hit is the planted explosion's own ring).
  - Consequence for the .bsc oracles: eneref.bsc's kind-2 smart
    trajectories are superseded by this arcade port; its kind-0/1
    sections remain valid parity references.
- **Game-over replay (playtest follow-up)**: the .bsc ended the
  program after Show.Game.Over; the C build now loops.  Second pass
  after playtest: the screen asks `PLAY AGAIN (Y/N)?` and reads the
  answer from the keyboard queue - y/Y replays a fresh game via
  game_start(), n/N or ESC returns to NeoBASIC.  Fire and mouse
  clicks are IGNORED on that screen (a click at the end of a game
  restarted too easily).  main.c wraps the session in a replay loop
  (the high score is saved before the screen shows, so a beaten
  record survives replays).
  - Verified by c/flowtest.c (restructured): the injected y exercises
    the real replay path - pre-replay rows W=2 SC=750 AM=10/20
    GO=1, then RP=1 W=1 SC=0 AM=10/20 AL=6 after the real
    game_start() (score/wave/ammo reset, cities rebuilt); a second
    forced game over answered n takes the quit path (QN=0 GO2=1).
    Harness notes: force_city_losses() factored out so both rounds
    share the six-impact shortcut; the deterministic rows moved
    below the playfield status (rows 6-11) with pre-replay values
    captured before the replay; the injected key's queued char must
    be drained or the harness falls through to the NeoBASIC banner;
    the inline HIGS save moved before the replay (game_start resets
    the score) and the run still overwrites storage/HIGS with the
    harness score - restore the real value afterwards.
- **Highscore load 16-bit wrap (found by playtest)**: the user's real
  38450 save read back as HI -27086 - atoi is 16-bit in cc65.  The
  load now uses atol.  (The .bsc's val() on a text number is fine;
  this was a C-port-only bug.)
- **Art provenance**: the user provided a 69 s arcade capture
  (gfx_src/atari000.avi).  Second pass on the flyer art with exact
  frame references from the user (jet from 0 s L->R, saucer from
  15 s R->L): both are MAGENTA in the arcade (the first white/grey
  designs were from memory).  Pixel shapes measured with a magenta
  mask + connected-component dump:
  - Jet (f120, flying right): 16 px fuselage bar, rear tail fin +
    tailplane, centre canopy, main wing swept down-and-back.  Redrawn
    as $8E; the existing sprite flip handles leftward passes.
  - Saucer (f1020, drifting left at y~97, 0.5 px/frame): a spoked
    starburst (solid stepped 12x4 core with inner and outer diagonal
    spokes), NOT the classic dome saucer.  Redrawn as $8F; symmetric
    so no flip needed.
  The smart missile's half-diamond (f1744) was measured the same way.
  A full-frame blob scan of this capture found no OTHER flyers - the
  waves played are early (trails, explosions, smart-bomb markers and
  the bonus-city tally only).  Art is swappable by editing
  make_sprites.py and re-running it plus makeimg (first 14 sprites of
  the bank remain byte-identical throughout).
- **Flyer speed note**: FLYER_SPEED is 8.8 px per update cycle (per
  frame, not per sim tick) - 1.5 px/frame is about 37 px/s at the
  usual ~25 fps, ~8.5 s to cross.  Under heavy load frames slow, so
  flyers slow with them.  Cosmetic pacing, tuned by one constant.

## Phase 12 - Arcade limits verification (playtest follow-up) - **DONE**

The user asked whether the 8-ABM limit (a .bsc frame-rate measure) matches
the original arcade, pointing at the rev 3 disassembly.  Verified against
6502disassembly.com/va-missile-command (MissileCommand rev 3):

- **ABM slots: arcade 8 = ours 8.**  LaunchAbm ($52bd) scans 8 in-flight
  ABM slots ("8 slots for in-flight ABMs"); the .bsc's 8 slots were not
  merely a CPU compromise - they match the arcade exactly.
- **Enemy slots: arcade 8, shared, = ours 8.**  UpdateIcbms ($5337) walks
  8 ICBM/smart-bomb slots; "we can have up to 8 bombs/ICBMs" ($5685).
  ICBMs and smart bombs share the slots (general missile slot index
  0-7 = ABMs, 8-15 = ICBMs/bombs, $5352); our kinds 0/1/2 share the 8
  enemy slots the same way.
- **Ammo: arcade 3 silos x up to 10 = 30 per wave (abms_left $a0,
  "LOW" at 4, "OUT" at 0) = ours 10 loaded + 20 reserve.**  Structure
  differs (one central base vs three silos), total does not.
- **Explosion slots: arcade 20, .bsc/ours 10 - FIXED.**  CreateExplosion
  wraps next_expl_slot at 19 ("total of 20 slots available", $587c);
  UpdateExplosions runs the 20 slots as 5 sets of 4 ($5461 comment).
  EXP_SLOTS is now 20; allocation keeps the .bsc oldest-order reuse
  (equivalent policy to the arcade's round-robin overwrite).  All scan
  loops already used EXP_SLOTS, so they scaled; exptest's kernel parity
  rows are unchanged (its scenarios use slots 0-2).
- **Arcade fire budget: PORTED as the default gate.**  CheckFireButtons
  ($526b-$5284) refuses a press when (in-flight + exploding ABMs) >= 16
  or when in-flight + exploding ABMs + live ICBMs + live bombs +
  exploding ICBMs/bombs (+ its one flier) >= 20 - the arcade's real
  frame-rate/slot protection, which the .bsc reduced to the coarser
  abm.active >= 8 opt-in guard.  The port now runs BOTH: the .bsc guard
  stays (default on, limit 8, no-enemy check) and the arcade budget is
  always on (arcade_fire_budget in entities.c).  Exploding ABMs are
  counted as explosions with hadTarget set (the ABM-detonation marker);
  each active flyer counts 1 (the arcade has a single flier slot).
  Refused presses play the tweet-tweet (the arcade's SFX_CANT_FIRE is
  preset $80, unusable on this firmware).  g_overloadCount now counts
  every refused press for MC_PROFILE.
  - NOT ported: the arcade's "nothing to shoot at -> hide crosshairs
    and refuse" ($5269) - the .bsc guard's no-enemy check covers the
    common case; firing at nothing is harmless here.
  - Harness bypass: g_fireGateOff (default 0) lets abmtest (parity
    target = the .bsc, which has no 16/20 budget) and benchtest
    (fixed load) skip the arcade gate.
- **Frame cost re-baselined (benchtest, 64-cycle burst):** 8/8/5 load
  = 19.65 cs/cycle with sound, 19.54 with a stubbed sound module
  (sounds_stub.c; identical state checksum, so the sound layer is NOT
  the cost) vs the phase-9 9.79 cs figure, which predates the Phase 11
  sprite/dodge work.  8/8/16 (arcade-scale explosion load) = 21.45
  cs/cycle: 11 more maintained explosions cost ~1.8 cs.  The remaining
  increase vs Phase 9 is not decomposed; plausible contributors are the
  per-cycle smart-head sprite API calls and richer concurrent blast
  churn under the 20-slot capacity.
- **Verified**: soundtest rows T=2 Q=2 (tweet paths, gate on) plus new
  B20=2 (budget total 21 refused), B16=2 (ABM budget 16 refused), and
  BOK=1 (budget clear -> launch whoosh) - the refusals exercised with
  the .bsc guard switched off so the arcade gate is what blocks;
  abmtest/exptest parity rows unchanged; smarttest, planetest, flowtest
  (incl. replay) and the in-game regression all pass.

## Phase 13 - Arcade ground art (playtest follow-up) - **DONE**

The user asked to make the cities and scenery look like the original,
using the capture.  Measured from gfx_src/atari000.avi frame 0 (the
wave-1 ground scene) with a two-colour mask (cityscan3.py): the arcade
ground uses exactly two colours - green (104,123,6) and blue
(13,58,115).  Capture-to-screen mapping: our_x = capture_x - 8, our_y =
capture_y - 4 (the capture's 6-row band, rows 210-215, lands on our
206-211, keeping GROUND_Y = 206 as the gameplay anchor).

- **Ground band**: 6 rows, full width, our rows 206-211.  Below it:
  black (the .bsc's navy fill, orange ground line and grey ridge hills
  are gone - the arcade has no hills).  render_draw_ridge keeps its
  name and caller but now repaints the band segment for the scenery
  restore path.
- **Cities**: six identical green skylines, 24 px wide (centre -12..
  +11), rows 198..207 - stepped towers (rel 4-5 tall, 8-9, 12-15,
  18-19), a 22-wide roof mass (rows 204-205) and a 24-wide base
  overlapping the band's top two rows.  cityX positions unchanged.
- **Battery**: a stepped blue dome, 30 px wide (our 146..175), rows
  196..205, drawn on our base centre 160 (capture centre 171); green
  centre tip rows 194..199 and green launcher tubes/windows inside the
  dome and on the band rows (206..211).  ABMs still launch from
  (160,196), under the dome tip.
- **Destroyed city** (capture frame 900): the skyline is cleared, the
  band top restored, a 2x2 green rubble block at the city's left edge
  (rows 204-205) and an 8-wide crater notch in the band (rows 208-209).
- **Damaged battery**: interpretation in the same colours (the capture
  never shows one): dome cleared, low mound rows 204-205, tubes
  removed.
- Colours: palette 10 (0,135,81) for the arcade green, palette 4
  (29,43,83) for the band blue - the closest firmware-palette entries.
- **Scenery cache adjustments**: the patch block is 36x20 (was 17x20)
  to cover a whole city or the dome; scenery_restore_band's vector
  branch repaints the band, black-below-band, cities ( +-13 window)
  and the base (144..179 window).  Ammo dots sit below the band on
  black (clear rect colour 0).
- **Verified** (smarttest.c phase E pixel probes, palette indexes):
  alive city roof/tower (CA/CT=0A), band (CB=04), dome tip/body
  (DT=0A, DB=04), dead-city rubble/notch/band-top (CR=0A, CN=00,
  CP=04), damaged-base mound + tubes-gone (HM=04, HT=04) and the
  repaired tip (HR=0A).  blittest updated for the new art (base probe
  P3/Q3 = the green tip 10; ridge probe now sky 0; ground probe now
  black 0; the harness destroy box no longer erases band rows the
  city draw does not own) - patch and vector-restore branches both
  verified.  planetest/flowtest (Y/N replay)/bench pass; bench
  unchanged (19.71 cs/cycle, same state checksum - the statics are
  not in the per-frame path).  Harness fix: smarttest/benchtest/
  planetest/blittest never set g_cityAlive, so they were drawing all
  cities DEAD (zero-initialised state); they now set the flags
  before refresh_cities.
- Known deltas, accepted: city x positions are the .bsc's (35/75/115/
  205/245/285) vs the capture's (39.5/77.5/117.5/207.5/245.5/281.5) -
  within 5 px, gameplay anchors kept; palette greens/blues are the
  firmware's nearest entries, not the capture's exact RGB.

## Phase 14 - Arcade target selection (playtest follow-up) - **DONE**

The user reported that in later stages the missiles focus on the
launcher and ignore the remaining cities.  Root cause in the port: the
.bsc-derived spawn_target redirected every missile whose rolled city
was already dead to the base, so with few cities left most missiles
piled onto it.  The arcade does not do that - SetIcbmTarget
($5791-$580b) picks randomly among UNTARGETED ALIVE cities, and aims
at a silo only when no untargeted city remains, or once its per-wave
cap is reached: destroyed-this-wave + currently-targeted-live cities
>= 3 (so a wave never destroys more than 3 cities).  When everything
alive is already targeted it re-picks (the arcade: any of its 9 ground
targets alive or dead; the port picks a random ALIVE target - bombing
rubble would just waste the missile, documented deviation).

- Ported as entities_pick_target (adapted to 6 cities + 1 base;
  "targeted" = an in-flight missile aims at that city/base);
  entities_pick_rnd_bit picks a random set bit.  Used by Spawn.Enemy,
  Split.Enemy (the arcade's SplitMirv runs each child through the full
  SetIcbmTarget at $577a - the .bsc's (target+1+2k)%7 formula is
  superseded) and the flyer MIRV drop.  The old spawn_target fallback
  is gone.
- g_citiesDestroyedWave (arcade cities_destroyed, wave-scoped): reset
  in game_start_wave, counted in destroy_city only when the city stays
  dead (a spare rebuild does not count).  Feeds the 3-city cap.
- Behaviour change to flag: from the arcade, once a wave has
  destroyed/targeted 3 cities, the REST of the wave aims at the
  launcher - remaining cities are protected until the next wave.
  That is the original's design.
- Verified by c/targettest.c (srand-seeded, 200 picks per scenario,
  row = 0 when every pick is correct): A all-alive spread (cities
  only, all six appear, never the base), B solo alive city always
  picked, C all-dead -> base, D cap reached with a targeted city ->
  base, E cap + base targeted -> doubles up on the targeted city,
  F everything targeted -> doubles up on the alive city.  All 0.
  enetest/smarttest/planetest/flowtest (Y/N replay)/bench and the
  in-game regression re-run clean.
- Harness/environment note: while re-running the suite back-to-back,
  the emulator intermittently started with a BLACK (never-rendered)
  window and later died with 0xC0000005 inside its sprite compositor
  (_SPXORDrawForwardLine, fixed fault offset), which looked like a
  smart-head-sprite bug.  Ruled out: not the head sprite itself
  (spritetest-style isolated sets, moving positions and never-defined
  slot hides all survive), not sound, not the split path, not the
  target code - the same enetest.neo runs 12 s alive three times in a
  row once the launches are spaced out.  The crashes were renderer
  initialisation failures under rapid emulator relaunching; harness
  runs now cool down between emulator launches.





## Phase 16 - Arcade speeds (playtest follow-up) - **DONE**

The user asked to verify the ABM and incoming-missile velocities
against the original arcade code (the rev 3 disassembly) and make the
game match.  Findings and changes:

- **Incoming missiles/bombs** (rev 3): each moves 1 px along its path
  every (delay + 1) frames at 60 Hz; the per-wave delay comes from
  icbm_spd_frac/int_tbl ($60a3/$60b2, 15 entries, wave capped 15):
  $04.$d0 at wave 1 down to $00.$00 at wave 15 - i.e. native px/s =
  60/(D+1), from 10.3 px/s (wave 1) to 60 px/s (wave 15).  The counter
  ratchets (whole part decrements per frame; on underflow add D and
  move everything one step), so the long-run rate is exactly
  1/(D+1).  The native fall is ~200 px (spawn y222 down-up coords to
  the city line at ~22).  The .bsc formula ((90+12w)*64/25, cap 819)
  was 2x the arcade at wave 1 and flattened to 80 px/s.
- **ABMs** (rev 3 UpdateAbms $53dd-$53e8): 3 path-units per frame from
  the OUTER launchers, 7 from the MIDDLE one (start x $7b).  Our
  single central base maps to the middle launcher.  The .bsc's fixed
  12 px/tick (=300 px/s) sits between the two.
- **Full-speed rule** (CheckWaveDone $5a1e-$5a38): once the player has
  no unfired ABMs, no in-flight ABMs and no explosions, the movement
  delays zero (everything moves 1 px/frame, 60 native px/s) until the
  wave ends; cleared at wave start ($5b4b).  Not in the .bsc at all.
- **Adaptation to our geometry**: our fall is 212 px vs the arcade's
  ~200 (x1.06); our city layout is wider (spans 250 px vs 164), so no
  single scale matches every shot.  Calibrations (documented):
  falls are scaled x1.06 so FALL TIMES match the arcade exactly
  (px/s = 63.6/(D+1), 8.8 px/tick = px/s * 10.24); ABMs use the
  middle-launcher ratio 7 x the full-speed rate = 4557 (8.8) =
  445 px/s, which matches the arcade on vertical shots - horizontal
  shots are proportionally longer in our wider layout (true since
  the .bsc too).  Wave 15 and full speed share 651.
- **Implementation**: the per-wave table in entities.c (enemy_speed,
  superseding the .bsc formula); the velocity block factored out of
  entities_spawn_enemy_at into enemy_aim_velocity(i, speed) with a
  new Enemy.tx field (the re-aim needs the target x); g_fullSpeed
  (arcade full_speed_flag) evaluated per frame in update_enemies,
  rescaling every in-flight enemy on the 0->1 transition; the
  smart-bomb evade step now scales with the bomb's speed (the
  arcade's evade move is 1 px per gated move - the same rate as
  normal motion); wave start clears the flag.  ABM_VSCALE 4557
  supersedes the .bsc ABM_SPEED 12.
- **Verified** (targettest rows G/H/I): wave-1 vertical spawn vy=112,
  wave-15 vy=651, and one real update_enemies pass with no
  ammo/ABMs/explosions re-aims the in-flight enemy to 651 (0,651).
  smarttest re-run: the speed-scaled dodge shows ST=-8,0 (a full
  sideways evade at the wave-7 rate), DODGE=1, no trail, art probes
  unchanged.  enetest completes all 48 frames with the new speeds
  (wave-12 vy=641 straight-down; magnitude checks on the diagonals);
  abmtest/enetest's .bsc velocity parity is superseded by the arcade
  speeds (their kernel/oracle structure remains).  exptest,
  soundtest, planetest, flowtest (Y/N), targettest, bench (20.12
  cs/cycle) and the in-game regression all pass.
- **Harness bug found and fixed (enetest)**: enetest crashed the
  emulator (0xC0000005 in its sprite compositor, fixed offset
  0x1af2d) once the smart head sprite was driven without a prior
  sprite-system reset.  enetest now calls render_load_bank +
  render_init_sprites (neoSpritesReset) before any sprite API use -
  the real game always does this at boot, so there is no game bug.
  This corrects the Phase 14 note that blamed the environment: the
  rapid-relaunch black-window failure is real and separate, but the
  recurring enetest crash was the missing sprite reset.  spritetest
  (throwaway, deleted) isolated that paced/held/hidden/moved sprite
  states at partial boxes are all safe - only the un-reset harness
  crashed.



## Phase 17 - Arcade explosions (playtest follow-up) - **DONE**

The user asked to verify the explosion size, expansion rate and
lifetime against the original arcade code and make the port match.
Findings from the rev 3 disassembly and the port changes:

- **Size**: the arcade's expl_radii_tbl ($54b7) is 0,0,2,3,4,...,13,
  13,12,...,1,0 - a maximum radius of 13 native px, walked by the
  per-slot radius index (CreateExplosion starts the ABM sequence at 0;
  the radius carries the ABM/ICBM flag bit for expiry).  The .bsc-era
  formula grew radius 4 to 56 (4/turn then shrink) - 4x the arcade's
  size.
- **Expansion rate**: the index advances ONCE per explosion update
  ($546f), and explosions update one set of 4 (of 20) per frame
  ($5458) - so each blast advances one radius step every 5 frames.
  The .bsc advanced radius every turn5 slot too, but the larger
  radii made the blasts much bigger faster.
- **Lifetime**: 28 steps ($1b) x 5 frames = 140 frames = 2.33 s per
  blast.  The .bsc was 36 updates = 180 cs = 1.8 s but with much
  bigger geometry.  The number of slots (20) was already matched
  (Phase 12).
- **Shape**: DrawExplosion/DrawOctagon ($5e71-$5ec6) draws a ONE-PIXEL
  octagonal RING outline per radius step (expanding rings painted in
  the cycling colour, shrinking rings erased in colour 0), with the
  arcade's shallow-slope step (ydelta = xdelta+1; xdelta = radius -
  ydelta*3/8) - the deltas meet around 18/18.  The .bsc drew solid
  pink boxes (two rects, ink 14).  Playtest correction: the first
  octagon port recomputed ydelta from xdelta each step, which
  collapsed the ring to the four cardinal points (an expanding X) -
  the ROM increments ydelta by 1 per iteration and derives xdelta
  ($5eb5-$5ec6).  Concentric outlines fill the blast solid (every
  intermediate ring stays painted, as in the arcade); the colour is
  the .bsc-era blast ink 14 - the arcade palette-cycles its blast
  colour between two indices per frame, which the firmware palette
  cannot reproduce statically (documented deviation).
- **Collision band**: CheckCollision uses the CURRENT radius ($54d6),
  not radius+7.  The port's hit/dodge thresholds now carry the
  geometry: hit = r+5 (a 6-px-thick band keeps the .bsc-era near-miss
  margin at the larger radius), dodge = r+10 (the smart bomb's 8-peek
  diamond tops out at 8 px).  Hit/dodge tests (centre distance <=
  band) are unchanged.
- **Implementation**: the 28-step radius sequence ported into
  g_expRadiiPx (x1.2 playfield scale, so 13 native px = 16 of ours;
  native 2R+1 px diameter ~ 1.2x on our 320x240); update_enemies'...
  update_explosions walks the age as the SEQUENCE INDEX (catch-up
  replays per tick, capped at EXP_SEQ_END 27), expiry at the end of
  the sequence, and the drawn band steps from the previous table
  radius to the new one via render_explosion_band (paint expanding /
  erase shrinking, shared with the clear path); render_draw_explosion
  now draws the arcade octagon ring (the .bsc box shape is retired);
  entities_clear_explosion_area widened to +-36 for the larger
  geometry.  Collision thresholds (hit/dodge/hit2/dodge2) are
  re-seeded per step.
- **Verified**: exptest's collision kernel rows now show the arcade
  geometry (radii 0,2,4,8,12,16,20,24; kill rows at the 18-px band;
  deaths D 13/14/14/15/16 = 2.33 s lifetime at the 60-Hz cadence;
  radius stays 27 after expiry).  smarttest RB5 is now clean (the
  smaller blasts no longer reach the old probe point) with the dodge
  unaffected (ST=-8,0).  enetest/planetest/flowtest/soundtest/
  targettest and the in-game regression pass; planetest's flyer kill
  score is now 200 (the smaller blast no longer catches the
  just-dropped MIRV - documented in the harness).  Bench 19.46
  cs/cycle (the octagon rings draw fewer API calls than the solid
  boxes).  Playtest follow-up: the first octagon port drew an
  expanding X (ydelta recomputed from xdelta each step - the ROM
  increments ydelta by 1); fixed and verified pixel-by-pixel by
  c/expltest.c (P1-P6: cardinal and corner ring points painted, ring
  hollow, centre hollow, shrink erases through the real clear path,
  colour = blast ink 14); the filled octagon confirmed on screen.



## Phase 23 - Explosion-slot limit verification - **DONE**

The user asked to verify that the oldest-explosion reuse (when the
slot limit is hit) uses the CURRENT limit, not an earlier smaller
value.  Verified with c/limittest.c (throwaway): drive the real
entities_create_explosion 25 times at distinct positions.

- The limit itself: EXP_SLOTS is 20 (game.h, the arcade value since
  Phase 12) and g_explosions is declared [EXP_SLOTS]; the reuse scan
  (entities.c $Create.Explosion block: first-free pass over
  EXP_SLOTS, then the oldest-order pass over EXP_SLOTS) indexes with
  the same macro - there is no leftover 10 anywhere (grep: only the
  macro definition and the declaration/call sites).
- limittest rows: E=20 (all 20 slots live after filling past the
  limit); R=1,2,3,4,5 (creates 21-25 reuse slots 0,1,2,3,4 in order -
  the oldest-order scan walks all 20 slots and picks the true
  oldest); A=1,1 (reused slots alive again); S=21,20,6 (slot 0
  carries the 21st creation serial, slot 19 the 20th, slot 5 the
  6th - the order bookkeeping is monotonic and the reuse picked the
  genuine minimum).
- Note: the arcade does NOT reuse-oldest - it overwrites the next
  round-robin slot unconditionally (next_expl_slot decrements
  through all 20, $5876-$587e).  The port's oldest-order reuse is
  the .bsc mechanism kept for Phase 5 parity; behaviourally close
  (both evict the oldest blast when full) but not identical: the
  arcade's overwrite can clobber a slot that still has steps left if
  20 blasts overlap.  Documented; the port's version is strictly
  gentler (it evicts the smallest serial).



## Phase 24 - Collision cadence fix (playtest follow-up) - **DONE**

The user reported that after the arcade explosion change, the game
"misses/ignores" shots: ABMs detonate and incoming missiles survive.
Root cause found and fixed:

- The arcade checks explosion-vs-missile collisions ONLY for the set
  of 4 explosions updated that frame - a 5-frame cadence per blast.
  The disassembly documents the consequence itself ("it's possible
  for a missile to sneak through an explosion if it's moving
  quickly"); the arcade tolerates it because its missiles move
  ~1 px/frame, so a 5-frame window (<= 5 px of travel) cannot skip
  the 14-px kill band.
- Our missiles move up to 10 px per frame batch (2.5 px/tick x 4
  batched ticks at later waves), so a 5-frame window is up to 50 px -
  more than double the 21-px kill band (radius 16 + 5).  Incoming
  missiles regularly tunneled through blasts between checks: the ABM
  detonated, the missile walked through the band unharmed, and the
  shot looked ignored.  The .bsc-era build masked this with its huge
  63-px kill band (radius 56 + 7).
- Fix: the collision pass now runs for EVERY alive explosion EVERY
  frame, decoupled from the 5-frame radius/draw cadence (which keeps
  the arcade scheduling for the visual growth).  The collision pass
  is pure C (distance checks, no API calls), so the arcade's
  performance reason for the cadence does not apply in the port.
  Documented deviation: this deliberately fixes the arcade's own
  tunneling bug, which our faster missiles expose.
- Also checked while investigating: the fire path itself (poll, edge,
  queue, budget, slots, ammo) is unchanged and every refusal plays
  the tweet; the fire budget (16/20) counts live blasts as the arcade
  does, and refused presses under blast activity are
  arcade-authentic (SFX_CANT_FIRE) - with the long arcade blast
  lifetime they are more frequent, and the tweet can be masked by the
  constant detonation booms on channels 2/3.
- Verified: exptest kill rows tighten (K 1:0 1:1 1:3 1:4 1:6 - kills
  land on the first frames the band covers instead of straggling to
  frames 2-4; deaths at the blast's expiry frame 13-14 as before);
  enetest/flowtest (Y/N)/smarttest unchanged; full build and in-game
  regression pass.



## Phase 25 - Frame-rate profile after the explosion change - **DONE**

The user reported the game slowing when many explosions are active
(and a jet/saucer crossing).  Profiled with the bench harness, which
turned out to have a blind spot: it reset each blast's age to 0 every
frame, which made the draw band empty (radius 0 -> 0) and never
measured the blast rendering.  The bench now cycles the blast ages
through the radius sequence so every update paints/erases real bands.

- **Before (realistic blast bands, current code): 57.68 cs/cycle** at
  the maintained 8/8/5 load - versus ~20 cs before the explosion
  change.  The per-pixel octagon cost ~96 API draw calls per ring
  (about 0.25 cs each), with a band of 1-2 rings per updating blast,
  two blasts updating per frame.
- **Fix: grouped-rect disc fills.**  The union of the arcade's
  concentric staircase rings is a FILLED octagon whose row
  half-widths come from the same 3/8 stepping; rendering the fill as
  one solid rect per group of rows sharing a half-width (~11 API
  calls per update, idempotent over the painted interior) reproduces
  the identical visible result - expansion repaints the disc at the
  new radius; shrink erases the old disc (exact per-pixel rect erase)
  and repaints the smaller one; expiry erases and, for ground blasts,
  restores the band/cities the rings overlapped.  Colour = the
  .bsc-era blast ink 14 (the arcade palette-cycles its blast colour,
  not reproducible statically - documented).
- **After: 20.07 cs/cycle** (same checksum - same deterministic
  state), a 2.9x improvement; the game no longer crawls under blast
  load.
- Interim attempt rejected: rendering each ring as 8 straight lines
  between the staircase's integer vertices cut the API calls but the
  chords did not tile like the staircases do (the filled disc showed
  black diagonal gaps - screenshots in gfx_src during the pass).
- The 32x32-sprite-blast idea was also rejected after runtime
  probes: this firmware build composites 32x32 bank sprites at the
  wrong size (a ~5 px blob for a 31 px disc, with image ids $C5 and
  $45 both tried) and its sprite-position readback does not track
  32x32 sprites at all (returns -1,-1 while 16x16 readbacks work).
  make_sprites' 32x32 sheet reverted to blank; blasts render as
  bitmap fills.
- Entities simplification: the blast no longer pollutes the bitmap,
  so Clear.Explosion.Area/Clear.Explosion.Frame retired - create just
  registers the blast, expiry/eviction erase the disc (colour 0 fill)
  and restore the band for ground blasts; the drawn field is unused
  (kept for struct parity).  The per-frame collision pass (Phase 24)
  is unchanged.
- Verified: expltest pixel probes (solid disc: cardinal/centre
  painted, boundary exact, corner painted; shrink erases the outer
  disc exactly, keeps the inner disc and centre); smarttest, enetest,
  planetest (flyer kill back to 250 - the per-frame collision pass
  catches the dropped MIRV in the blast), limittest, targettest,
  soundtest, flowtest (Y/N) and the in-game regression all pass.



## Phase 26 - Blast expiry/clear fix (playtest follow-up) - **DONE**

The user reported that the grouped-rect blasts "do not render
correctly and do not clear when they are done".  Root cause: the
arcade radius sequence ENDS at radius 0 (radii 1, 0, 0, 0 at the tail
- the blast shrinks to nothing before the slot expires), and the
expiry erase called render_blast_fill with the post-sequence radius -
which is 0, and the fill returns immediately for radius <= 0.  So the
last painted small disc (radius 1-2) was never erased: blasts froze
on screen as small stuck discs, and for ground blasts the scenery
restore was skipped too (its bbox test also used the collapsed
radius).

- Fix: capture the LAST PAINTED radius (the pre-update
  g_explosions[i].radius) before the age advance; the expiry erase
  and the scenery-restore bbox both use it.  The catch-up loop
  repaints hit/dodge bands per step but the disc paint happens once
  per update with the final state, so the pre-update radius IS the
  last painted state.
- Also: the shrink and expiry black erases punch holes in
  overlapping trails/blasts; both now request the deferred redraw so
  the overlapped dynamics repaint (the .bsc-era mechanism, dropped
  during the grouped-rect rewrite).
- Verified: exptest (deaths at the blast expiry frames 13-14, radius
  sequence to 27, kills at the first band-covered frames), expltest
  probes, enetest, smarttest, flowtest (Y/N) and the in-game
  regression all pass.



## Phase 27 - Stuck-blast fix: slot rotation + dead paint path - **DONE**

The user reported blasts "still not rendering correctly - they render
after the kill, then do not shrink and disappear; they stay in place
until something else overwrites them".  Two independent root causes,
both found with probes before touching code:

- **Slots 10..19 never updated.**  The update schedule was the .bsc's
  five-parity selection (i = (k+turn5)%5*2 + parity), which only ever
  reaches slots 0..9 - the .bsc had 10 explosion slots, the port has
  the arcade's 20.  slotfreeze proved it: after 300 frames slots 10/11
  were still alive/age 0 while slots 0/5 had expired.  Blasts created
  past 10 concurrent alive stayed on screen until slot eviction
  overwrote them - exactly the report.
  Fix: the arcade's round-robin (rev 3 $546f area): 4 blasts update per
  frame via a rolling cursor over all EXP_SLOTS slots, advanced past
  every slot actually taken, so the pass deadline can slow the rotation
  but never skip a slot.  costprobe measured the real in-game rotation
  under the +2 cs pass budget: 7 frames (a blast's 28-step sequence
  runs in 7 catch-up updates, so ~3-4 s wall; the arcade's own wall
  time is 2.33 s at 60 fps).
- **The direct paint path was dead code (Phase 26 regression).**  The
  Phase 26 "lastr" fix moved the .radius update BEFORE the paint
  branch, whose guard compared r != .radius - always false.  Blasts
  then only ever reached the screen through the deferred redraw pass
  (rendered late, at whatever the current radius was), never painted
  the expansion, and never shrank on screen.  groundprobe caught it:
  M1 (centre painted mid-shrink) read 0 while the scenery probes
  passed trivially because nothing had ever been painted.  Fix: the
  paint guard compares against lastr - the radius actually on screen.

Also carried over from the .bsc Clear.Explosion.Frame/Area behaviour,
dropped in the Phase 25 rewrite: the black erase now repairs the
status strip (status.dirty when the bbox reaches y < 20) and restores
the ground band/cities when it reaches the strip, on both the shrink
erase and the expiry erase (blast_repair_erase helper).

Numbers: a real blast update costs ~0.33 cs (costprobe part A); the
maintained-load bench is 34.65 cs/cycle with painting live (4 blast
updates/cycle under the new schedule vs 2-3 before; the 24.54 reading
in between was measuring the dead paint path).  The deferred redraw
drain coalesces per frame, so shrink bursts cost one full dynamic
repaint per frame, not per step.

Verified: groundprobe (5 pixel probes + mid-shrink screenshot: discs
shrinking into the band, cities/base intact), slotfreeze (uniform
progression + clean expiry across slots 0/5/10/11), exptest (kills at
frame 1, deaths at frames 31-32, all slots expire - run window
extended to 40 frames), expltest, limittest, abmtest, enetest,
smarttest, planetest, targettest, soundtest, flowtest, costprobe,
benchtest, and the in-game regression (HI 44765 intact).

## Phase 28 - Fire gate lets you shoot the flyers - **DONE**

The user reported: with no inbound missiles but the jet or saucer on
screen, firing was impossible - the .bsc guard's no-enemy check
(g_enemyN == 0 -> refuse) counts only missile enemies, and the flyers
are tracked separately in g_flyers[], so a lone flier locked the player
out of shooting it (the arcade lets you kill the plane and saucer).

Fix: the guard's no-enemy check now also scans FLYER_COUNT - fire is
refused only when the sky is truly empty (no missiles AND no flyer).
The arcade's "nothing to shoot at" rule ($5269) is thus carried in its
refuse half (crosshair HIDING remains unported); the previous "not
ported" note in entities.c and docs/README.md was corrected.

Verified with three new soundtest probes driving the real fire path:
BF=1 (no missiles, saucer alive -> the press launches, whoosh on ch 1),
BNF=2 (empty sky -> refused, tweet-tweet on ch 1) and BSB=1 N1 (a
kind-2 smart bomb spawned through the real path increments g_enemyN
and the press launches - smart bombs share the enemy slots and the
same count, so a smart-bomb-only sky was never locked out); all prior
soundtest rows, abmtest (its g_enemyN=1 seed unaffected), flowtest and
the in-game regression (HI 44765) pass.

## Suggested order of work (task-sized)

1. Phase 0 scripts + VS Code files + hello gate.
2. Phase 1 wrapper harness (incl. `neo6502_api.c` fixes it exposes).
3. Phase 2 loop + profile macro.
4. Phase 3 static scene + screenshot compare.
5. Phase 4 input + fire guard.
6. Phase 5 ABMs → explosions → enemies (+ benchmark workload).
7. Phase 6 trails/explosions rendering + crosshair sprite.
8. Phase 7 blit cache.
9. Phase 8 game flow + highscore.
10. Phase 9 measurement, cleanup, doc updates.

Phases 1–4 are each well under a session; Phase 5 is the big one and can be
split (ABM/explosion/enemy sub-phases, each independently verified against
the seeded workload).
