# Missile Command Optimization Plan

## Objective

Reduce the cost of the Neo6502 BASIC frame update without changing gameplay.
Use inline 65C02 machine code only for kernels where profiling supports the
change. Preserve [missile_command.bsc](missile_command.bsc) as the source of
truth and generate the `.bas` artefact only with the project toolchain.

## Measured Baseline

A temporary profiled copy of `missile_command.bsc` skipped the title screen and
measured 99 calls to the three update routines:

| Routine | Total time | Average/call | Share |
|---|---:|---:|---:|
| `Update.Enemies()` | 336 cs | 3.39 cs | 53.7% |
| `Update.Explosions()` | 188 cs | 1.90 cs | 30.0% |
| `Update.ABMs()` | 102 cs | 1.03 cs | 16.3% |

The emulator instruction trace contained 849,004 instructions. This baseline
measures emulator wall time in centiseconds, not CPU cycles, and is not a
scientific benchmark. Each stage must record a before-and-after run using the
same emulator, emulator arguments, wave state, and approximate active entities.

## Optimization Order

1. Add persistent measurement instrumentation.
2. Optimize enemy movement and collision first.
3. Optimize fixed-point movement shared by enemies and ABMs.
4. Optimize ABM movement and collision second.
5. Optimize bulk explosion updates.
6. Run final regression and benchmark comparison.

Do not optimize trails, scenery restoration, mouse input, sprite updates,
spawning, or scoring during the same implementation stage. These areas did not
rank first in the measured update cost.

## Stage 1 - Add Benchmark Instrumentation

Add a reusable, opt-in profiling mode to `missile_command.bsc`. Record elapsed
centiseconds for:

- `Update.Enemies()`
- `Update.ABMs()`
- `Update.Explosions()`
- `Draw.Frame()`
- The complete frame update
- Number of active enemies, ABMs, and explosions

Write the accumulated values to emulator storage periodically or on exit.
Keep profiling disabled by default so normal gameplay is not affected.

### Acceptance Criteria

- `missile_command.bsc` passes the NeoBasic checker.
- The program tokenises without errors.
- Profiling output is durable and correctly identifies sample count.
- Gameplay behavior is unchanged with profiling disabled.
- A fixed 100-frame or 500-centisecond run is repeatable to within the
  emulator environment's normal timing noise.

### Prompt

```text
Add opt-in profiling instrumentation to missile_command.bsc.

Requirements:
- Preserve the source of truth and existing behavior.
- Add a small profile-enabled flag, disabled by default.
- Measure Update.Enemies(), Update.ABMs(), Update.Explosions(),
  Draw.Frame(), and the complete frame update using time().
- Include sample counts and active enemy, ABM, and explosion counts.
- Store accumulated measurements in storage/PROFILE.DAT or a similarly
  persistent emulator-storage file.
- Do not add machine-code changes in this stage.
- Run the NeoBasic checker and tokenise missile_command.bas.
- Start the tokenised program with "missile_command.bas@page exec".
- Report exact before/after values for a repeatable scenario.

Do not modify missile_command.bas, basic.tok, or memory.dump by hand.
```

## Stage 2 - Measure a Controlled Enemy Scenario

Before changing the kernel, establish a controlled benchmark with enemies
active. The scenario must exercise:

- Normal enemy movement
- Fixed-point velocity and remainder updates
- Zone transfer
- Explosion collision
- At least one smart-missile dodge
- One enemy impact or destruction

Record at least ten 500-centisecond samples and separate active-count states:
low, medium, and high entity load.

### Acceptance Criteria

- Baseline enemy update time is recorded for low, medium, and high entity load.
- The same scenario can be replayed or recreated consistently.
- Profile output includes sample count and active entities.
- No intended gameplay behavior changes.

### Prompt

```text
Create a controlled benchmark scenario for the enemy-update hot spot in
missile_command.bsc.

Requirements:
- Enable the Stage 1 profiling mode.
- Exercise normal enemies and smart enemies.
- Include fixed-point movement, zone changes, explosion collisions, and
  destruction or impact behavior.
- Record low, medium, and high enemy/explosion counts.
- Collect at least ten 500-centisecond samples per load level.
- Preserve a copy of raw profile output and summarize totals and averages.
- Do not implement assembly yet.
- Verify with the NeoBasic checker and tokenised emulator run.

Report whether the enemy routine is the dominant measured hot spot in the
controlled scenario.
```

### Stage 2 Result

The controlled benchmark is implemented behind `storage/BENCH.ENEMY` and
`storage/PROFILE.ENABLE`. It skips the title screen, seeds deterministic enemy
and explosion slot loads, replenishes destroyed/expired entities, and switches
from low to medium to high load.

Raw results are stored in:

- `storage/PROFILE.L1.DAT`
- `storage/PROFILE.L2.DAT`
- `storage/PROFILE.L3.DAT`

The measured emulator-centisecond averages were:

| Load | Samples | Enemy cs/call | Explosion cs/call | ABM cs/call | Draw cs/call | Frame cs/call | Max enemies | Max explosions |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Low | 11 | 187.45 | 100.82 | 50.36 | 13.73 | 453.45 | 8 | 1 |
| Medium | 11 | 199.18 | 114.64 | 51.36 | 14.09 | 515.27 | 8 | 3 |
| High | 13 | 186.77 | 117.92 | 42.00 | 14.54 | 448.15 | 8 | 5 |

The enemy routine is dominant within the controlled update routines at low
and medium load. In the high-load run, explosion updates and enemy updates
are close to equal because benchmark maintenance and slot turnover changed
the active entity mix.

The benchmark confirms the original optimization priority: enemy movement and
collision should be first, followed by shared fixed-point movement and the ABM
kernel. Explosion slot updates remain a separate lower-priority candidate.

## Stage 3 - Inline-Assemble Shared Fixed-Point Movement

Extract only fixed-point movement that is common to enemies and ABMs.
The initial 6502 routine should accept a current position and 16-bit velocity
plus remainder and tick count, then return the updated position and remainder.

Keep array layouts and BASIC-facing state unchanged during this stage.
Use shared memory or registers that BASIC can consume safely; do not persist
machine-code state in BASIC zero page `$10-$41`.

Use the inline-assembler two-pass convention:

- Reset `p = mem` on every pass.
- Set `o = i*3`.
- Generate forward labels through the second pass.
- Keep `A`, `O`, `P`, `X`, and `Y` reserved for assembler/SYS interop.

### Acceptance Criteria

- Enemy and ABM fixed-point movement produce identical visible positions.
- Remainder values remain in the range `0..255`.
- Movement remains stable for 1 to 4 simulation ticks.
- Boundary and clamp behavior is unchanged.
- Machine code preserves BASIC state required by the SYS call.
- Target improvement: at least 10% average enemy-update time before broader
  kernel conversion.

### Prompt

```text
Implement only the shared fixed-point position update as inline 6502 machine
code in missile_command.bsc.

Requirements:
- Do not replace Update.Enemies() or Update.ABMs() wholesale yet.
- Add an alloc()-based inline assembler block with a two-pass label pass.
- Accept current position, velocity, remainder, and tick count.
- Update position by velocity*ticks/256 and preserve the remainder modulo 256.
- Keep results compatible with the existing BASIC variables.
- Do not use BASIC zero page $10-$41 for persistent machine-code state.
- Preserve the existing SYS and BASIC calling convention.
- Replace fixed-point movement expressions in enemies and ABMs only.
- Leave zone, collision, trail, and drawing logic in BASIC.

Verification:
1. Check missile_command.bsc with check_neobasic.py.
2. Tokenise missile_command.bsc to missile_command.bas.
3. Run missile_command.bas@page exec.
4. Exercise 1-, 2-, 3-, and 4-tick movement.
5. Verify remainders stay 0..255 and edge clamping is unchanged.
6. Re-run the controlled enemy benchmark.

Do not claim success unless timing improves consistently or explain a
non-performance blocker with emulator evidence.
```

## Stage 4 - Add an Assembly Enemy Movement Kernel

Move fixed-point movement and cheap per-slot state updates into one enemy
kernel. Start with one active enemy, then progressively enable all eight
slots.

The kernel should update:

- `enemy.x`
- `enemy.y`
- `enemy.rx`
- `enemy.ry`
- `enemy.last`

The kernel should return or write:

- New X/Y coordinates
- Whether a slot crossed its X boundary
- Whether a zone changed
- Whether the slot is still alive

Leave smart-missile dodging, explosion collision, impact/destruction, and
zone bucket modification in BASIC for this stage.

### Acceptance Criteria

- All eight enemy slots remain behavior-compatible.
- Position values match the Stage 1/2 baseline run.
- 1- and 4-tick skips produce the same travel as the BASIC implementation.
- Boundary flags match existing screen-edge behavior.
- Zone flags match existing 40-pixel zone calculations.
- Target improvement: at least 15% average enemy-update time.

### Prompt

```text
Implement a bulk inline-assembly enemy movement kernel in
missile_command.bsc.

Requirements:
- Process only enemy movement and cheap per-slot state updates.
- Update enemy.x, enemy.y, enemy.rx, enemy.ry, and enemy.last.
- Return status flags for X-edge boundary, zone change, and alive state.
- Leave dodging, explosion collision, impact/destruction, zone transfer,
  and drawing in BASIC.
- Maintain existing eight-slot array layout and existing 4-cs simulation ticks.
- Implement 1- to 4-tick movement.
- Preserve the existing side boundary behavior at X=4 and X=316.
- Preserve zone index calculation as enemy.x\40.

Rollout:
1. Convert one slot behind a diagnostic flag.
2. Convert all slots through the kernel.
3. Keep the BASIC movement path available as a fallback during testing.
4. Remove the fallback only after comparison tests pass.

Verification:
- Run the NeoBasic checker and tokenise.
- Run the emulator and test enemy positions visually and in profile output.
- Compare baseline and assembly runs at low, medium, and high enemy counts.
- Verify no off-by-one, remainder, or repeated-boundary behavior.

Accept this stage only if enemy-update average time improves by at least 15%
without changing movement or destruction behavior.
```

## Stage 5 - Move Enemy Collision Checks to Assembly

After movement is stable, add an assembly collision pass for:

- Smart-missile distance-to-explosion checks
- Enemy-to-explosion hit checks
- Ground impact detection

Keep destruction side effects in BASIC. The kernel should report candidate
enemy and explosion indices, then BASIC should call existing destruction,
impact, or dodge procedures.

### Acceptance Criteria

- Squared-distance comparisons remain mathematically equivalent.
- Smart dodging only reverses velocity under the existing dodge radius.
- Enemy destruction only occurs inside the existing hit radius.
- Ground impact is detected at `enemy.y >= ground.y`.
- No BASIC procedure call occurs from machine code.
- Target improvement: additional 10% enemy-update time at medium/high load.

### Prompt

```text
Add an enemy/explosion collision pass to the Stage 4 inline-assembly kernel
without moving BASIC side effects into machine code.

Requirements:
- Scan active enemies against active explosions.
- Use squared-distance comparisons with the existing hit/dodge radii.
- Detect ground impacts.
- Return hit/dodge/impact flags and relevant indices to BASIC.
- Keep Destroy.Enemy(), Impact.Enemy(), Create.Explosion(), and
  Dodge.Enemy() in BASIC.
- Do not call BASIC procedures from machine code.

Verification:
- Run every NeoBasic/check/tokenise/emulator step.
- Test overlapping and exactly-on-radius values.
- Test smart dodge at edge and interior explosion positions.
- Test normal enemies inside hit radius and outside hit radius.
- Test ground impact while no explosions are active.
- Re-run low, medium, and high load benchmarks.

Accept this stage only if it adds at least 10% enemy-update improvement and
preserves all collision behavior.
```

## Stage 6 - Optimize the ABM Kernel

Convert ABM movement and target/bucket collision after enemy optimization.
The first pass should cover fixed-point position updates and target hit
testing. The second pass may add enemy bucket scans.

Do not remove the existing zone bucket data structure.

### Acceptance Criteria

- ABM target positions and velocities match existing behavior.
- The fixed-point segment target hit test retains the same 6-pixel radius.
- Enemy hit testing retains the same 7-pixel radius.
- Zone buckets are still scanned only near the ABM flight segment.
- Existing explosion creation and ABM parking logic remains in BASIC.
- Target improvement: at least 15% ABM-update time.

### Prompt

```text
Implement the ABM movement and collision kernel in
missile_command.bsc.

Rollout:
1. Convert ABM fixed-point movement and target-hit testing.
2. Benchmark before converting enemy bucket scans.
3. Convert only the nearby zone bucket enemy scan if the isolated target
   kernel does not achieve enough improvement.

Requirements:
- Preserve the existing 8-slot layout and 4-cs velocity model.
- Preserve target-radius squared distance <=36.
- Preserve enemy-radius squared distance <=49.
- Preserve existing zone bucket data and reduce the BASIC loop overhead.
- Return hit target/enemy indices and final coordinates to BASIC.
- Keep Create.Explosion(), Destroy.Enemy(), Park.ABM(), and trail drawing in
  BASIC.
- Do not call BASIC procedures from machine code.

Verification:
- Run the NeoBasic checker and tokenise.
- Start the emulator with missile_command.bas@page exec.
- Test straight shots, off-axis shots, and target reached exactly.
- Test enemy hits in X zones Z-1 through Z+1.
- Test simultaneous shots and low/high ABM active counts.
- Re-run ABM benchmarks.

Accept this stage if ABM-update average time improves by at least 15%.
```

## Stage 7 - Optimize Explosion Slot Updates

Convert the ten-slot explosion age/radius pass only after enemy and ABM
kernels are stable. Machine code should update age, radius, hit radius, and
dodge radius. BASIC should remain responsible for drawing and scene restoration.

### Acceptance Criteria

- Blast ages and radii remain identical for 1- to 4-tick updates.
- Expired slots become inactive and have the same effective state.
- Hit/dodge squared radii match existing code.
- Drawn-stage transitions remain in BASIC.
- Target improvement: at least 10% explosion-update time.

### Prompt

```text
Implement bulk explosion slot updates as inline 6502 machine code in
missile_command.bsc.

Requirements:
- Process the ten explosion slots.
- Update exp.age, exp.radius, exp.hit, exp.hit2, exp.dodge, exp.dodge2,
  exp.last, and expiration state.
- Preserve 1- to 4-tick update behavior.
- Preserve the age/radius formula and minimum radius.
- Leave Draw.Explosion(), Clear.Explosion.Area(), Park.Explosion(), and
  scenery restoration in BASIC.
- Do not call BASIC procedures from machine code.

Verification:
- Run the NeoBasic checker and tokenise.
- Run the emulator.
- Test slot lifetime, radius growth, shrinking, minimum radius, and expiration.
- Verify exact hit/dodge squared-radius values.
- Re-run low, medium, and high explosion-count profiles.

Accept this stage only if explosion-update average time improves by at least
10% and visual/explosion behavior is unchanged.
```

## Stage 8 - Final Regression and Benchmark

Run final validation with:

- The original BASIC-only benchmark
- The staged assembly implementation
- Low, medium, and high entity counts
- At least ten samples per configuration
- Normal title, wave, bonus, and game-over flows

Use a controlled emulator invocation and record:

- NeoBasic checker result
- Tokeniser result
- Emulator startup result
- Profile totals and averages
- Instruction-trace hotspot counts, if collected
- Any gameplay differences

### Acceptance Criteria

- No NeoBasic dialect or tokeniser errors.
- Emulator starts with `missile_command.bas@page exec`.
- Normal gameplay behavior is preserved.
- Combined enemy, ABM, explosion, and frame updates improve versus the
  BASIC-only baseline.
- No regression in low-entity scenarios.
- Final source contains no temporary benchmark code or diagnostic flags.

### Prompt

```text
Complete final validation for the optimized Missile Command implementation.

Requirements:
- Keep missile_command.bsc as the source of truth.
- Remove temporary benchmark-only branches unless opt-in profiling is retained.
- Run check_neobasic.py.
- Tokenise missile_command.bsc to missile_command.bas.
- Run missile_command.bas@page exec.
- Run low, medium, and high enemy/ABM/explosion scenarios.
- Collect at least ten 500-centisecond samples per scenario.
- Compare against the original BASIC-only baseline:
  - Enemy average 3.39 cs/call
  - ABM average 1.03 cs/call
  - Explosion average 1.90 cs/call
- Exercise title, wave start, firing, enemy impact/destruction, smart dodge,
  city destruction, bonus, and game over.
- Review the instruction trace for regressions or unexpected hot loops.

Report:
- Checker and tokeniser status
- Emulator startup status
- Before/after per-routine averages
- Before/after complete-frame cost
- Worst remaining hot routines
- Whether any behavior changed
- Whether the optimization plan should stop or continue

Do not claim success without clean checker, tokeniser, emulator startup, and
profile evidence.
```
