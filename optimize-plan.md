# Missile Command Optimization Plan

## Objective

Improve [missile_command.bsc](missile_command.bsc) using the original
Missile Command algorithms and Neo6502-specific profiling evidence.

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

Raw Stage 2 profiles should be regenerated with the same emulator build,
entity counts, and 500-cs sampling interval whenever an optimization changes
this profile.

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
