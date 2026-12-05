# Missile Command Optimization Plan

> Historical record of the BASIC-era optimisation work.  The NeoBasic
> original (`missile_command.bsc`) was retired when the C port
> completed; it is recoverable from git history (present through commit
> `be5ca2f`), so the file links below resolve only in old checkouts.

## Objective

Improve missile_command.bsc (the retired NeoBasic original) using the
original Missile Command algorithms and Neo6502-specific profiling
evidence.

## Mouse polling experiment

An 80-frame, event-heavy emulator workload compared the cursor polling change
with the preceding source. It forced one simulation tick per frame, removed
update budgets, replenished enemies, launched ABMs, enabled the blitter, and
recorded timings while forcing mouse presence. Mean maximum polling gap per
frame fell from 52.2 cs to 9.88 cs; mean frame time increased from 56.3 cs
to 66.56 cs. Each run recorded 69 redraws and 113 enemy hits.

This synthetic, instrumented workload did not move the mouse and is not
representative of normal play or hardware. It measures polling opportunities,
not physical input-to-display latency. Interactive testing is still needed
to assess the benefit and the cost of the extra polling.

This plan prioritizes:

1. Lower CPU cost.
2. Lower BASIC and 64K memory use.
3. Preserved or improved gameplay behavior.
4. Measurable before/after emulator results.

The arcade disassembly is used as an algorithm and timing reference:

- <https://6502disassembly.com/va-missile-command/MissileCommand.html>

It describes the 1980 arcade game, not the Atari 2600-style reconstruction
implemented here. Arcade-only features should not be copied blindly.

## Invariants

- [missile_command.bsc](missile_command.bsc) remains the source of truth.
- [missile_command.bas](missile_command.bas) is generated, never edited by hand.
- Every optimization is isolated behind a Stage-specific opt-in trigger.
- BASIC fallback implementations remain available until their replacement is
  behavior-compatible.
- No machine code may persist state in NeoBasic's owned zero page `$10-$41`.
- A stage is complete only after checker, tokeniser, emulator, gameplay, and
  profiler validation.

## Original Neo6502 Profiler Baselines

These readings remain the fixed comparison baseline for all later work.

### Initial routine profile

| Routine | Total time | Average/call | Share |
|---|---:|---:|---:|
| `Update.Enemies()` | 336 cs | 3.39 cs | 53.7% |
| `Update.Explosions()` | 188 cs | 1.90 cs | 30.0% |
| `Update.ABMs()` | 102 cs | 1.03 cs | 16.3% |

The trace was 849,004 instruction executions. It is a wall-time/capacity
profile, not a cycle-exact CPU measurement.

### Controlled enemy benchmark

| Load | Samples | Enemy cs/call | Explosion cs/call | ABM cs/call | Draw cs/call | Frame cs/call | Max enemies | Max explosions |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Low | 11 | 187.45 | 100.82 | 50.36 | 13.73 | 453.45 | 8 | 1 |
| Medium | 11 | 199.18 | 114.64 | 51.36 | 14.09 | 515.27 | 8 | 3 |
| High | 13 | 186.77 | 117.92 | 42.00 | 14.54 | 448.15 | 8 | 5 |

### Inbound-motion starvation fix

The enemy slot scan was gated by `sim.end`. Under heavy explosion/ABM cleanup,
that allowed `Update.Enemies()` to exit before finishing the selected slots,
causing visible inbound pauses. The wall-clock exit was removed from the enemy
scan. The existing elapsed-tick/remainder logic still catches up missed ticks,
and the four-slot rotation continues to spread expensive work across frames.

### Free-running main loop

The 1-cs `wait` between simulation tick checks was removed. The main loop now
polls firing/ESC continuously until `time()` reaches the next 4-cs simulation
tick. This eliminates scheduled sleep delay and leaves elapsed-time batching
unchanged.

### Density profile with ABMs

A second controlled benchmark was run after trail, ABM-target, round-robin
explosion, enemy-collision, and crosshair stages. It now includes active
ABMs in the low, medium, and high load sets.

| Load | Samples | Enemy cs/call | Explosion cs/call | ABM cs/call | Draw cs/call | Frame cs/call | Max enemies | Max ABMs | Max explosions |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Low | 12 | 149.67 | 74.58 | 156.67 | 8.42 | 475.58 | 7 | 2 | 1 |
| Medium | 11 | 150.82 | 98.91 | 162.82 | 7.45 | 471.64 | 8 | 5 | 3 |
| High | 13 | 134.46 | 95.46 | 156.08 | 8.77 | 459.46 | 8 | 8 | 5 |

This profile identifies the ABM update loop, not drawing or the enemy
collision loop, as the next largest measured hotspot. The total frame
average remained roughly similar across low, medium, and high loads because
the benchmark maintained only 1-5 explosions and the individual ABM target
path was short-lived.

The next implementation priority should be Stage 6 overload protection,
followed by a focused ABM bucket-collision optimization. Limiting active
ABMs/explosions should reduce worst-case frame spikes even before an inline
assembly kernel is attempted.

### Controlled density reprofile

The benchmark now suppresses user input, wave spawning, and wave transitions.
Enemies move horizontally in bounded lanes, ABMs advance slowly toward distant
targets, and explosions are kept active away from both to prevent hit and
destruction events. Explosion expiry is disabled for this mode. The profiler
records per-window minimum and maximum live counts so each load can be verified
rather than inferred from its setup target.

Each row below is the weighted total routine time divided by its recorded call
count. The earlier density table mistakenly labeled the per-window totals as
`cs/call`; use this corrected run for subsequent comparisons.

| Load | Samples | Enemies / ABMs / explosions (min=max) | Enemy cs/call | ABM cs/call | Explosion cs/call | Draw cs/call | Frame cs/call | Enemy share of frame |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Low | 11 | 2 / 2 / 1 | 5.99 | 4.77 | 1.99 | 0.25 | 13.42 | 44.6% |
| Medium | 11 | 5 / 5 / 3 | 11.25 | 4.94 | 2.22 | 0.26 | 18.99 | 59.2% |
| High | 12 | 8 / 8 / 5 | 17.29 | 5.23 | 2.19 | 0.20 | 25.25 | 68.5% |

Every sample's recorded minimum and maximum matched its configured counts.
Enemy updates are the largest cost at all three loads, and their share rises
to 68.5% at high load. ABM updates are second; explosion updates and drawing
are substantially smaller.

This is a fixed-population workload, not a full gameplay simulation: it avoids
spawn, hit, expiry, and input paths to keep the counts invariant. Use it to
compare steady-state update costs; separately profile a controlled collision
or spawn workload before making claims about those paths.

Raw controlled profiles are in `storage/PROFILE.L1.DAT`,
`storage/PROFILE.L2.DAT`, and `storage/PROFILE.L3.DAT`.

### Quotient reuse and zone-boundary check result

`Update.Enemies` now computes each axis quotient once and only recomputes the
zone when X leaves the current 40 px bucket. Controlled benchmark (enemy
cs/call, low/medium/high): 5.99/11.25/17.29 before, 6.04/11.14/17.03 after.
The change is within noise (about 1.5% at high load), so arithmetic and zone
bookkeeping are not the dominant enemy cost.

## Recommendations From the Second Arcade Disassembly Review

Reviewed routines: `UpdateIcbms`, `UpdateAbms`, `MoveMissile`,
`UpdateExplosions`, `CheckCollision`. Drawing routines were not reviewed.

Arcade differences relevant to this port:

- Collision is explosion-centric: only the current set of 4 explosions
  (of 20) tests collisions each frame, so each explosion tests once every 5
  frames. Only ICBMs/bombs/fliers are tested, never ABMs. Explosions below
  line 33 (city/silo impacts) skip collision entirely.
- All ICBMs advance in lockstep from one global 8.8 delay counter, with no
  per-slot catch-up multiply or clamp.
- Per-missile 8.8 increments are precomputed; arrival is a sign-compared
  crossing test.
- Trails are drawn incrementally (head pixel recolored, new head drawn).
- No spatial zones; with 8 slots a linear scan is used.

Planned steps, in priority order:

1. **Explosion-centric collision.** Each updated explosion tests the 8 enemy
   slots (X-range reject first); skip ground-level explosions. Removes the
   per-enemy explosion loop from `Update.Enemies`. *(Implemented, see below.)*
2. **Drop or A/B the zones.** Measure `Add.Enemy`/`Remove.Enemy`/boundary
   cost against a linear scan of 8 slots; remove them if they do not pay.
3. **Dodge only near explosions.** Gate `Dodge.Enemy` on a coarse range test
   and run it on the explosion cadence.
4. **Lockstep enemy movement.** One global delay counter and fixed step per
   enemy, removing `last(i)`/`steps`. Changes pacing; needs a play test.
5. **Review incremental head/trail drawing** instead of a `line` call per
   enemy per frame (enemy timer includes this draw). Measure first.

Items 1 and 4 change gameplay feel (hit timing, pacing) and need a play test
in addition to the benchmark.

### Step 1 implementation: explosion-centric collision

`Explosion.Hit.Enemies(j)` is called from both branches of `Update.Explosions`
for each explosion that is updated and still alive, unless
`ENEMY.COLL.ENABLE` is set (the kernel path keeps its own per-enemy test).
It skips explosions with `y >= ground.y-6` unless benchmarking, and rejects by
X range before the squared-distance test. The inline per-enemy explosion loop
in `Update.Enemies` was removed.

Deviation from the invariants: this replaced the default path rather than
sitting behind an opt-in trigger; revert via git if needed. Behavior change:
an explosion tests only on its update turn, so fast enemies can pass through
as in the arcade. The benchmark bypasses the ground skip so its explosions
(y = 220) still exercise the new path.

Result: see "Step 1 result" below.

### Step 1 result

Controlled benchmark (counts verified min = max = target in every sample;
explosion cost includes the new hit tests):

| Load | Enemy cs/call | Explosion cs/call | Frame cs/call | Enemy before | Frame before |
|---|---:|---:|---:|---:|---:|
| Low (2/2/1) | 3.43 | 2.28 | 10.98 | 6.04 | 13.37 |
| Medium (5/5/3) | 5.43 | 2.64 | 13.76 | 11.14 | 18.82 |
| High (8/8/5) | 7.79 | 2.89 | 16.35 | 17.03 | 24.93 |

High-load enemy time fell 54% (17.03 to 7.79) and frame time 34% (24.93 to
16.35). Explosion cost rose about 0.7 cs. The benchmark never produces hits,
so hit/destroy behavior still needs a play test.

### Overload limit relaxed to ABM slot count

The arcade has no explosion-based fire block I could find (8 ABM slots, 20
explosion slots; only MIRV splitting is blocked at 12+ explosions). The guard
was changed from `abm.active+exp.active >= 12` to
`abm.active >= abm.overload.limit` with the limit set to `abm.slots` (8).
Explosions remain capped by their 10 slots. The benchmark gained load 4
(8 enemies / 8 ABMs / 10 explosions, `storage/PROFILE.L4.DAT`). Also changed
in this pass: `abm.speed` 4 to 6, ABM hit-test precision 1/4 to 1/64, and
fire taps read from the keyboard buffer. Counts verified min = max = target;
`OVERLOAD.COUNT` was 0 in every run.

| Load | Enemy cs/call | ABM | Explosion | Frame cs/call |
|---|---:|---:|---:|---:|
| 1 (2/2/1) | 3.42 | 4.86 | 2.29 | 11.00 |
| 2 (5/5/3) | 5.45 | 5.20 | 2.67 | 13.87 |
| 3 (8/8/5) | 7.71 | 5.24 | 2.87 | 16.40 |
| 4 (8/8/10) | 8.10 | 5.38 | 2.99 | 17.02 |

Doubling explosions from 5 to 10 at full enemy/ABM load costs only about
0.6 cs per frame, so the relaxed limit is affordable in steady state.

When all ten explosion slots were occupied, an arriving ABM was removed even
though no explosion could be allocated. Explosion creation now clears and
reuses the oldest slot when full; active explosions remain capped at ten.
Explosion collision checks retain their original center and radius if their
slot is reused during a chain reaction. A focused emulator harness verified
full and available-slot allocation and a two-enemy chain reaction. This does
not address the frame-time spikes from clearing and redrawing dynamic objects.

### ABM collision broad-phase

Historical result: ABMs now pass through enemies and explode at their
launch-time target, so the in-flight enemy collision scan below was removed.
The ABM nominal speed is now 12 pixels per 4 cs tick. Explosion/enemy
collision remains in place.

The ABM update then rejected targets and enemy candidates outside the
flight segment's Y range, expanded by seven pixels, before doing the segment
projection. The existing target and enemy distance tests were unchanged.
An isolated emulator harness exercising the actual update procedure passed
28 target/enemy boundary, stationary, and signed-motion cases.

| Load | ABM cs/call before | ABM cs/call after | Frame cs/call before | Frame cs/call after |
|---|---:|---:|---:|---:|
| 1 (2/2/1) | 4.86 | 4.84 | 11.00 | 11.08 |
| 2 (5/5/3) | 5.20 | 5.17 | 13.87 | 13.95 |
| 3 (8/8/5) | 5.24 | 5.09 | 16.40 | 16.13 |
| 4 (8/8/10) | 5.38 | 5.21 | 17.02 | 17.26 |

These are small changes and frame time is effectively unchanged in this run.
All samples maintained their target counts, but the benchmark's ABMs move
very slowly and do not hit anything. The routine also stops at a time budget,
so call timings alone do not measure how many slots were actually updated.
Play testing and a representative collision workload are still needed.

### Event-heavy redraw batching

An isolated 80-frame stress workload forces one simulation tick per frame,
replenishes enemies, repeatedly fires ABMs, and removes update time budgets.
Its instrumentation streams results to a file after timing each frame; this
avoids the earlier profiling-array out-of-memory error. It adds measurement
overhead, uses the 1 cs `time()` clock, and is intentionally more severe than
normal gameplay.

| Metric | Immediate redraws | Batched redraws |
|---|---:|---:|
| Mean frame time | 91.72 cs | 54.79 cs |
| Median frame time | 96 cs | 60.5 cs |
| 95th percentile frame time | 149 cs | 71 cs |
| Maximum frame time | 165 cs | 77 cs |
| Dynamic redraw calls | 344 | 65 |
| Total dynamic redraw time | 3,616 cs | 663 cs |

Both runs recorded 31 ABM trail clears, 149 enemy clears/hits, 164 explosion
clears, and 39 launches. These results compare this synthetic workload, not
normal play or hardware frame rates.

Clears now restore scenery immediately but defer dynamic repainting during
simulation updates until one flush before wave-end handling. Clears outside
that region still repaint immediately. This is a default-path change rather
than a separate opt-in stage. Redraw time moves outside the individual update
timers, but remains included in the frame timer.

An emulator pixel harness compared immediate and batched clears across 100
sampled pixels and checked live ABM/enemy trails, a blast, and restored base
and ground. Separate harnesses passed explosion-slot reuse, a two-enemy chain,
and a forced wave transition with no pending redraw. A fresh normal build
reached the title screen. Interactive play testing is still needed for
smoothness and visual artifacts.

### Scenery restore blitter microbenchmark

Two fresh emulator runs compared the actual `Restore.Scenery.Band` procedure
with isolated blitter prototypes. A pristine 320-by-50-pixel scenery strip
(rows 190-239, 16,000 bytes) was copied into graphics RAM. The full-strip
prototype uses the simple blit; the clipped prototype uses a rectangular blit
and expands the X range to cover intersecting cities and the base. Both
skip blitting when the cleared area ends above row 190.

Each result is the mean of six 20-call samples (three per run); `time()` has
1 cs resolution. Timings include BASIC loop/dispatch overhead but exclude the
initial cache capture, clearing, dynamic redraw, and cache maintenance.

| Clear band | Original cs/call | Full-strip blit cs/call | Clipped blit cs/call |
|---|---:|---:|---:|
| Sky only (y2=180; no scenery restore) | 0.33 | 0.10 | 0.40 |
| City (x=20-50, y2=200) | 3.42 | 0.32 | 1.22 |
| Base (x=145-175, y2=205) | 3.19 | 0.31 | 1.13 |
| Full width (y2=239) | 6.33 | 0.32 | 1.40 |

Both runs reported zero blitter API errors. Complete 16,000-byte framebuffer
captures matched in the sky and full-width cases, but differed from the
original by 1 pixel in the city case and 15 pixels in the base case. The
differences occur on ridge edges: the original redraws a clipped line whose
integer endpoints do not always match the original full ridge. These
prototypes are therefore not pixel-identical replacements.

The full-strip copy also erases dynamic content outside the original clear
band; it would need the existing repaint to restore trails, blasts and ammo
dots. Neither prototype tests overlapping objects, gameplay, cache refresh
after city/base changes, or graphics-RAM ownership with loaded sprites.
The speedup is a microbenchmark result, not a measured frame-time improvement
or hardware result. The game had not yet been changed for that test.

### Opt-in blitter implementation

`storage/BLIT.ENABLE` enables a full-strip cache in graphics RAM at
`$90:4000`; without it, the original BASIC restore remains active. The game
checks the loaded graphics header before reserving the 16,000-byte strip.
The cache is captured after the clean playfield is drawn, and the city/base
regions are refreshed after they are repainted. Blitter failures are reported
instead of being silently ignored.

A full-strip restore could erase older rings belonging to another explosion.
When an active explosion is near the scenery strip, restoration instead uses
the BASIC path. Focused emulator checks covered both paths, old explosion
rings, live trails, city destruction/rebuilding, and base damage/repair.

An event-heavy comparison used the same 80-frame profiler as above, with
comment-only lines removed from both instrumented builds to fit memory:

| Metric | BASIC restore | Opt-in blitter |
|---|---:|---:|
| Mean frame time | 54.50 cs | 53.25 cs |
| Median frame time | 61 cs | 59 cs |
| 95th percentile frame time | 70 cs | 66 cs |
| Maximum frame time | 75 cs | 69 cs |

Both runs recorded the same 31 ABM clears, 149 enemy clears/hits, 164
explosion clears, 39 launches, and 65 dynamic redraws. This is one synthetic,
instrumented run per configuration, not evidence of a comparable improvement
in normal play or on hardware. Interactive gameplay testing is still needed.

### Pixelated explosions

The ring renderer was replaced with solid, stepped pink blasts that grow and
shrink. Shrinking clears the previous frame and requests a dynamic redraw so
overlapping explosions, trails and scenery are restored.

The event-heavy emulator workload above was rerun after the faster ABMs and
removal of in-flight ABM collision checks. With the blitter enabled, two ring
baseline runs averaged 46.36 and 46.30 cs per frame; the final pixelated
renderer averaged 51.55 cs per frame. The 95th percentile was 58 cs for both
ring runs and 64 cs for the pixelated renderer. All three runs recorded 69
dynamic redraws, 55 ABM clears, 113 enemy clears/hits, 158 explosion clears,
and 62 launches. This synthetic, instrumented workload is not a measurement
of normal gameplay or physical hardware.

Focused emulator tests covered all screen corners, shrinking and expiry over
live trails and overlapping blasts, low scenery, deferred redraws, and both
blitter and round-robin modes. Interactive visual and smoothness testing is
still needed.

## Findings From the Arcade Disassembly

The arcade implementation provides these useful patterns:

1. `MissileMove` stores integer and fractional parts independently.
2. Missile paths are calculated once, then advanced with one 8.8 addition per
   axis.
3. Target arrival is determined by crossing a target coordinate rather than
   by exact equality or repeated SQR/dot-product math.
4. Sixteen missile/bomb slots are used: eight ABMs and eight incoming
   ordnance slots.
5. Explosions are distributed over round-robin sets; not every explosion
   checks every missile every frame.
6. One collision pass covers ICBMs, smart bombs, and fliers, while player
   ABMs use separate movement logic.
7. Enemy trails are represented by framebuffer drawing and backing
   information, not 128 historical vertices per enemy.
8. The arcade imposes overload protection instead of allowing unlimited
   active missiles and explosions.
9. Crosshair movement uses accumulated fractional motion and clamps axes.

These findings map to the Neo6502 implementation as follows:

| Arcade pattern | Neo6502 target |
|---|---|
| 8.8 missile motion | Replace repeated SQR/dot-target calculations |
| Distributed explosion updates | Reduce per-frame frame-time spikes |
| Compact trails | Reduce current 2,048 trial vertex entries |
| Single collision pass | Combine enemy collision work |
| Entity overload limit | Prevent firing after total entity limits |
| Fractional crosshair motion | Improve held-key/mouse consistency |

## Stage 1 - Compact Enemy Trail Storage

Replace both 128-point vertex arrays with bounded smart-trail storage.

### Target

```basic
dim enemy.vtx(7,31),enemy.vty(7,31)
```

The 32-point form reduces the combined trail arrays from 2,048 entries to
512 entries. A 16-point ring can be considered only after behavior validation.

### Changes

- Preserve `enemy.sx(n)` and `enemy.sy(n)` as the straight-trail fallback.
- Store bend points only for smart enemies.
- Record a vertex only after a dodge or boundary reversal.
- Reject duplicate vertices.
- Use a fixed maximum, replacing the oldest vertex if the ring is full.
- Update [Clear.Enemy.Trail()](/t/bobwi/Projects/neo_missle_cmd/missile_command.bsc)
  and [Draw.Enemy.Trail()](/t/bobwi/Projects/neo_missle_cmd/missile_command.bsc)
  to accept ring-bounded data.

### Acceptance criteria

- No NeoBasic array OOM.
- Normal missile trails remain straight.
- Smart-missile dodge trails remain visually continuous.
- Destruction and impact erase every currently visible trail segment.
- A capped trail cannot leave stale pixels.
- The original 128-point behavior is no worse than the 32-point behavior.

### Prompt

```text
Optimize enemy trail storage in missile_command.bsc.

Requirements:
- Replace the 128-point vertex arrays with 32 points per enemy, or add a
  validated ring structure with the same memory footprint.
- Keep enemy.sx(n)/enemy.sy(n) as the straight trail fallback.
- Store vertex points only for smart-missile reversals/dodges.
- Ignore duplicate vertices.
- Update Add.Enemy.Vertex(), Draw.Enemy.Trail(), and
  Clear.Enemy.Trail().
- Preserve all existing trail clearing and Redraw.Dynamic() behavior.
- Do not edit generated .bas, .tok, or memory.dump files.

Verification:
1. Run check_neobasic.py.
2. Tokenise missile_command.bsc.
3. Run missile_command.bas@page exec.
4. Verify normal missile trails, smart-missile dodges, boundary reversals,
   impact clearing, destruction clearing, and dynamic scenery redraw.
5. Record tokenised .bas size and emulator startup/memory behavior.
6. Re-run the low, medium, and high profiler baselines.

Accept this stage if visual behavior is preserved and memory usage/stability
improves without a frame-time regression greater than 5%.
```

### Stage 1 result

Implemented a bounded 32-point trail history:

- Combined trail storage changed from 2,048 entries to 512 entries.
- Memory capacity reduced by 75%.
- Duplicate vertices are ignored.
- When the history is full, the oldest point is removed and the newest point
  is appended.
- Straight-line spawn paths remain connected through `enemy.sx(n)` /
  `enemy.sy(n)`.
- Draw and clear paths now include the spawn-to-first-bend segment.

Verified:

- NeoBasic checker passed.
- Tokeniser passed.
- Emulator reached `Warm boot $806` with `missile_command.bas@page exec`.
- Generated BASIC grew from 25,357 bytes to 25,957 bytes due to the additional
  bounded-history and redraw logic; the runtime trail array footprint was
  reduced by 1,536 entries.

The user-facing smart-trail, destruction, impact, and redraw cases still need
an interactive or scripted gameplay pass before declaring this stage visually
complete. No frame-time regression comparison is available yet.

### Trail artifact cleanup

The 32-point history is frozen at 32 vertices instead of shifting entries.
This prevents stale segments from being erased with a newer list of points.
Trail deletion now erases the complete trail bounding rectangle once, clears
it to the bitmap background, restores the scenery band, and redraws every live
dynamic object. This replaces missed segment-by-segment black-line erasure.

### ABM trail artifact cleanup

ABM termination now uses the same bounding-box cleanup pattern as enemy
trails. The area between the central launch point `(160,196)` and the ABM
current position is cleared once, scenery is restored, and live trails,
explosions, and the crosshair remain drawable through `Redraw.Dynamic()`.
This replaces direct line erasure in both target-hit and enemy-hit paths.

## Stage 2 - Fixed-Point ABM and ICBM Paths

Use launch-time 8.8 path components instead of repeated SQR and segment
projection calculations.

### Arcade mapping

- Calculate X and Y integer/fractional increments once.
- Advance both axes with 16-bit fixed-point additions.
- Detect target crossing using the target coordinate and velocity sign.
- Preserve the existing target radius and collision behavior.

### Implementation target

Create procedures or an inline `SYS` routine that can:

- Set X/Y fixed-point positions.
- Set X/Y fixed-point increment values.
- Advance a slot by 1 to 4 simulation ticks.
- Return crossing flags for X/Y target axes.

The first implementation should remain BASIC and array-compatible.
Inline assembly should be introduced only after behavior parity.

### Acceptance criteria

- Fired ABM position is visually identical at ordinary and edge targets.
- 1-4 tick movement remains stable.
- Path arrival handles targets without exact X/Y equality.
- Target radius behavior remains compatible.
- ABM vertical/horizontal crossing is correct for negative and positive
  velocity.
- No division by zero or SQR call remains in the active ABM path.
- BASIC fallback remains available.

### Prompt

```text
Replace ABM segment/SQR target calculations with fixed-point launch paths in
missile_command.bsc.

Requirements:
- Calculate X/Y 8.8 or equivalent fixed-point velocity components once during
  Fire.ABM().
- Store positions and remainder fractions in existing ABM state or a clearly
  isolated extension.
- Advance ABM X/Y with fraction and integer components.
- Detect target crossing using direction and target coordinate, not exact
  equality.
- Preserve 6-pixel ABM target radius and 7-pixel enemy hit radius.
- Keep BASIC target and bucket collision side effects in BASIC.
- Keep a fallback path for emulator behavior comparison.

Verification:
1. Run the NeoBasic checker and tokenise.
2. Start with missile_command.bas@page exec.
3. Test horizontal, vertical, diagonal, negative-X, and edge targets.
4. Test exact and just-beyond target coordinates.
5. Test enemy hits at the 7-pixel boundary.
6. Re-run the profiler.

Accept this stage if ABM update average improves by at least 15% or frame
timing is reduced without any ABM target-path behavior change.
```

### Stage 2 result

Implemented an opt-in launch-time fixed-point ABM path:

- `storage/ABM.PATH.ENABLE` selects target-coordinate crossing logic.
- Normal builds retain the original segment/target projection fallback.
- The launch path stores existing `abm.vx(n)`/`abm.vy(n)` in 8.8 form and
  advances them through the existing fixed-point remainder arrays.
- Target arrivals use X/Y crossing direction instead of SQR/dot target
  projection.
- The final target radius check remains squared and limited to 36.

Verified:

- NeoBasic checker passed.
- Tokeniser passed.
- Normal fallback emulator startup reached `Warm boot $806`.
- Fixed-crossing emulator startup reached `Warm boot $806`.

No repeatable active-ABM timing run was available in this pass, so a 15%
ABM-update improvement is not claimed. The fixed path remains opt-in and the
original projection fallback remains intact for staged behavior comparison.

## Stage 3 - Round-Robin Explosion Updates

Adopt the arcade's distributed update model.

### Target

- Use 10 explosion slots, split into two or five round-robin sets.
- Update and collision-test only one set per frame.
- Preserve age/radius formulas, but postpone collision checks for a bounded
  number of simulation ticks.
- Keep the existing slot lifetime and maximum radius.

### Acceptance criteria

- Explosion lifetime remains 36+ age ticks.
- One set advances per frame.
- No active explosion is skipped indefinitely.
- Collision misses introduced by round-robin scheduling are bounded.
- Scene clearing and dynamic redraw remain correct.
- Frame-time spikes are lower or total explosion-update cost is lower.

### Prompt

```text
Implement round-robin explosion updates in missile_command.bsc.

Requirements:
- Split the ten explosion slots into a deterministic set schedule.
- Update/draw only the active set selected for the current frame.
- Run enemy collision checks for only that set.
- Preserve expiration and radius formulas.
- Keep Clear.Explosion.Area(), Restore.Scenery.Band(),
  Redraw.Dynamic(), and Draw.Explosion() in BASIC.
- Do not call BASIC procedures from machine code.

Verification:
1. Run the NeoBasic checker and tokenise.
2. Run low, medium, and high explosion scenarios.
3. Test exact radius boundaries and expiration.
4. Compare visual rings and trail restoration.
5. Profile explosion and complete-frame timing.

Accept this stage if explosion-update cost drops by at least 10% or frame
time spikes are measurably reduced.
```

### Stage 3 result

Implemented an opt-in round-robin explosion schedule:

- `storage/EXP.ROUND.ENABLE` enables five deterministic sets of two explosion
  slots.
- Normal builds retain the original five-slot/two-parity explosion update.
- The active set is updated for age, radius, hit/dodge radii, expiration,
  drawing, and scenery clearing.
- Smart-missile dodge and enemy hit scans check only the active two-slot set.
- The set advances once after the enemy update pass, keeping update and
  collision scheduling synchronized.
- `exp.round.set` resets at wave start.

Verified:

- NeoBasic checker passed.
- Tokeniser passed.
- Normal fallback emulator startup reached `Warm boot $806`.
- Round-robin emulator startup reached `Warm boot $806`.

No repeatable controlled explosion profile was available in this pass, so a
10% cost reduction is not claimed. The staged mode remains opt-in and the
original fallback remains intact.

## Stage 4 - Compact Enemy Collision Kernel

Move only the enemy/explosion and enemy/ground calculations into a compact
BASIC or assembly kernel after fixed paths are stable.

The kernel should return:

- Candidate enemy slot
- Candidate explosion slot
- Hit/dodge/ground-impact flags
- Smart-dodge direction

Do not call BASIC procedures from machine code.

### Smart-missile dodge behavior

Use one escape direction and remember it for the smart missile until it exits
the current danger region. Do not repeatedly reverse velocity while a missile
remains in an explosion.

### Acceptance criteria

- Squared-distance radius comparisons remain exact.
- Smart enemies choose one stable escape direction.
- They do not oscillate while inside an explosion.
- Ground impact remains `enemy.y >= ground.y`.
- Existing destruction and impact side effects remain in BASIC.

### Prompt

```text
Optimize enemy/explosion collision work in missile_command.bsc.

Requirements:
- Preserve the existing 8 enemy and 10 explosion slot layouts.
- Add a compact BASIC or assembly collision pass.
- Return hit/dodge/impact flags and indices to BASIC.
- Keep all destruction, scoring, city, base, scenery, and explosion side
  effects in BASIC.
- Replace repeated dodge reversals with one stored escape direction.
- Preserve exact hit and dodge squared-radius thresholds.

Verification:
1. Run the NeoBasic checker and tokenise.
2. Test edge/interior values for hit and dodge radii.
3. Test smart-missile escape and re-entry behavior.
4. Test ground, city, base, and explosion impacts.
5. Re-run controlled low, medium, and high enemy profiles.

Accept this stage only if enemy-update average improves at least 10% and
collision behavior is preserved.
```

### Stage 4 result

Implemented an opt-in compact enemy collision kernel:

- `storage/ENEMY.COLL.ENABLE` selects the staged kernel.
- Normal builds retain the original dodge and explosion-hit loops.
- The kernel reports hit and ground-impact flags to BASIC.
- Destruction, impact, scoring, zone, scenery, and explosion side effects
  remain in BASIC procedures.
- Smart enemies store `enemy.dodge.dir(n)` and keep one escape direction until
  they leave the danger radius.
- The kernel uses exact squared-distance hit and dodge thresholds.

Verified:

- NeoBasic checker passed.
- Tokeniser passed.
- Normal fallback emulator startup reached `Warm boot $806`.
- Compact-kernel emulator startup reached `Warm boot $806`.

No repeatable controlled collision profile was available in this pass, so a
10% enemy-update improvement is not claimed. The staged mode remains opt-in
and the original collision loops remain intact.

## Stage 5 - Crosshair Fractional Motion

Make held-key and mouse/keyboard movement consistent with the arcade pattern.

### Target

- Accumulate fractional crosshair motion instead of always multiplying aim
  speed directly.
- Clamp X to `8..312` and Y to `8..185`.
- Preserve absolute mouse aiming.
- Preserve edge clamping and fire behavior.

### Acceptance criteria

- Held-key movement remains smooth across slow frames.
- No movement jumps after a pause.
- Mouse absolute targeting remains unchanged.
- Boundary clamping is unchanged.

### Prompt

```text
Improve crosshair motion in missile_command.bsc.

Requirements:
- Keep mouse absolute positioning unchanged.
- Accumulate held-key movement with X/Y fractional remainders.
- Preserve the existing 8/312 and 8/185 clamps.
- Cap movement after pauses.
- Add no per-frame allocation.

Verification:
1. Run checker and tokeniser.
2. Test mouse movement, held arrows, pause recovery, and corner clamps.
3. Compare existing fast/slow-frame behavior.
4. Profile input and complete-frame cost.
```

### Stage 5 result

Implemented opt-in held-key fractional crosshair motion:

- `storage/AIM.FIXED.ENABLE` selects the staged 8.8 held-key path.
- Mouse reads remain absolute and retain the existing clamping.
- `aim.rx` and `aim.ry` accumulate held-key fractional movement.
- Remainders reset after mouse movement and wave start.
- Pause-jump ticks remain capped at 10 by the existing `Move.Aim()` logic.

Verified:

- NeoBasic checker passed.
- Tokeniser passed.
- Normal fallback emulator startup reached `Warm boot $806`.
- Fractional crosshair emulator startup reached `Warm boot $806`.

Interactive held-arrow, pause-recovery, and corner-clamp behavior was not
available in this pass, and no repeatable input/frame profile was collected.
The staged mode remains opt-in and the original direct movement fallback
remains intact.

## Stage 6 - Overload and Shooting Limits

Adopt the arcade's entity safety strategy without changing its exact arcade
economy.

### Target

Prevent ABM firing when:

- Active ABMs plus ABM explosions reach a tuned threshold.
- Incoming enemies plus active smart bombs exceed a tuned threshold.
- There are no live targets.

Keep target-aware, three-silo/firing behavior changes out of this stage.

### Acceptance criteria

- Repeated fire input cannot create unlimited in-flight entities.
- Existing ammo and reload behavior remain unchanged.
- The user receives clear low/out behavior if retained.
- A tuned overload threshold removes known frame-time spikes.
- At normal loads, firing is not blocked unexpectedly.

### Prompt

```text
Add a Neo6502 overload guard to missile_command.bsc.

Requirements:
- Count active ABMs, ABM explosions, live enemies, active explosions, and
  smart-bomb enemies.
- Reject Fire.ABM() when the existing tuned entity threshold is reached.
- Preserve the existing 8-slot ABM and 10-slot explosion limits.
- Preserve ammo decrement behavior only for successful launches.
- Do not alter city/base or wave scoring.

Verification:
1. Run checker and tokeniser.
2. Test 0, 1, 8, and overloaded ABM states.
3. Test normal enemy and explosion mixtures.
4. Verify low/out ammo behavior remains correct.
5. Profile maximum-load frame costs.
```

### Stage 6 result

Implemented a default `active ABMs + active explosions >= 12` firing guard.
A second guard rejects firing when `enemy.n = 0`.

- Successful launches still use the existing ammo decrement and slot search.
- Rejected launches do not consume ammo or ABM slots.
- `storage/ABM.OVERLOAD.OFF` restores the pre-guard behavior for comparison.
- The existing profiler records `OVERLOAD.COUNT`.

Verified:

- NeoBasic checker passed.
- Tokeniser passed.
- Guarded emulator startup reached `Warm boot $806`.
- Comparison emulator startup with `ABM.OVERLOAD.OFF` reached `Warm boot $806`.

No repeatable overload/frame-time comparison was available in this pass, so
the 12-entity threshold is a conservative first tuning value rather than a
claimed measured optimum.

## Stage 7 - Inline 6502 Kernel, If Still Profitable

Only after the BASIC fixed-point, trail, collision, and round-robin changes
are stable should inline 65C02 machine code be used for a remaining hotspot.

Likely candidates:

- Fixed-point X/Y advance.
- Radial or squared-distance collision loops.
- Enemy slot movement.
- Trail ring scanning.

Do not replace all BASIC runtime logic in one step.

### Acceptance criteria

- Complete NeoBasic checker/tokeniser validation.
- 1-4 tick movement matches BASIC behavior.
- Radius boundary comparisons match exactly.
- Machine code preserves BASIC state.
- Benchmark improvement exceeds Stage-specific cost and emulator-risk thresholds.
- A BASIC fallback remains selectable.

### Prompt

```text
Add only the highest remaining measured kernel as inline 65C02 machine code.

Requirements:
- Build and test a BASIC implementation first.
- Allocate code with alloc() and assemble in two passes.
- Reset p=mem and use o=i*3 for labels.
- Pass inputs through shared memory or A/X/Y, never BASIC zero page $10-$41.
- Keep all BASIC procedure side effects outside the SYS call.
- Retain a BASIC fallback.

Verification:
1. Run checker and tokeniser.
2. Run low, medium, and high profiles.
3. Run behavior parity tests.
4. Test emulator startup and memory stability.
5. Compare instruction trace hot addresses.

Do not accept machine code unless the final profiler demonstrates a repeatable
improvement and no behavior or memory regression.
```

### Update.Enemies inline-assembler attempt

The first `Update.Enemies()` movement-only 65C02 prototype was not accepted.

- The positive fixed-point case produced `position=161,remainder=0` for
  position 160 plus velocity 256 for one tick.
- The negative and multi-tick cases did not complete reliably in emulator
  testing.
- The prototype was removed.
- BASIC fixed-point enemy movement was restored.
- Normal checker, tokeniser, and emulator startup passed after restoration.

Machine-code work should resume only after a smaller, standalone kernel is
isolated and verified for positive, negative, and 1–4 tick cases.

### City state between waves

`Start.Game()` restores all six cities once. Subsequent calls to
`Start.Wave()` preserve `city.alive(i)`, so the next wave begins with exactly
the cities that survived the previous wave. Bonus spare cities can still
rebuild a destroyed city through `Destroy.City()`; replaying the game sets
`city.start.new.game` again and restores the full starting state.

## Stage 8 - Final Regression and Comparison

### Required comparison data

Compare the optimized build against both original Neo6502 baselines:

- Initial enemy average: `3.39 cs/call`
- Initial explosion average: `1.90 cs/call`
- Initial ABM average: `1.03 cs/call`
- Low enemy average: `187.45 cs/call`
- Medium enemy average: `199.18 cs/call`
- High enemy average: `186.77 cs/call`
- Low/medium/high complete frame averages: `453.45 / 515.27 / 448.15 cs/call`
- Instruction trace: `849,004` executed instructions

Record:

- Checker status.
- Tokeniser status.
- Tokenised `.bas` size.
- Emulator startup status.
- Memory dump or OOM status.
- Per-routine totals and averages.
- Complete-frame totals and averages.
- Active entity counts.
- Instruction trace hotspot addresses.

### Acceptance criteria

- Emulator starts with `missile_command.bas@page exec`.
- No NeoBasic dialect or tokeniser errors.
- No OOM or emulator memory corruption.
- Gameplay behavior is preserved or intentionally reviewed.
- Enemy routine improves at least 15% from the Stage 2 controlled profile.
- Complete frame cost improves without low-load regressions.
- Trail storage decreases from 2,048 entries.
- Temporary benchmark triggers are removed.

### Prompt

```text
Complete final optimization validation.

Requirements:
- Keep missile_command.bsc as the source of truth.
- Remove temporary benchmark triggers unless retained deliberately.
- Run check_neobasic.py.
- Tokenise missile_command.bsc.
- Start missile_command.bas@page exec.
- Repeat low, medium, and high profiles.
- Collect at least ten 500-cs samples per load.
- Exercise title, wave start, normal missiles, smart dodges, ABM launches,
  impacts, explosions, city/base destruction, wave bonus, and game over.

Compare against:
- Initial enemy 3.39 cs/call
- Initial explosion 1.90 cs/call
- Initial ABM 1.03 cs/call
- Controlled enemy 187.45/199.18/186.77 cs/call
- Controlled frame 453.45/515.27/448.15 cs/call
- Original trace 849,004 instructions

Report:
- Checker and tokeniser status
- `.bas` size
- Emulator startup and memory status
- Before/after per-routine averages
- Before/after complete-frame averages
- Remaining hotspot addresses
- Memory footprint change
- Gameplay differences
- Whether each stage remains enabled or is reverted

Do not claim success without checker, tokeniser, emulator startup, and
repeatable profile evidence.
```
