# Missile Command C Port Optimization Plan (revised)

> Measured optimization plan for the Neo6502 C port (`src/`, `include/`,
> `build.sh`). Reviewed against current sources. Active phases are written
> as one-edit-per-step prompts for a small local model.
>
> Rule from `AGENTS.md`: after every source edit, rebuild and re-run the
> affected harness smoke before reporting success. Do not claim runtime
> behavior without running it.

## Status

- **Phase 5:** complete (5.1-5.2).
- **Phase 1:** complete (1.1a-1.3b). Step 1.4 deferred/skipped.
- **Phase 2:** complete (2.1-2.2).
- **Phase 4:** deferred (not completed).
- **Phase 3:** deferred.
- **Phase 6:** deferred.
- **Phase 7:** deferred/partial (profile build run captured, but no heavy-load before/after baseline).

## Objective

Reduce per-frame work under heavy load (8 enemies + 8 ABMs + 5-10
explosions) by removing redundant mid-frame mouse reads and cheapening
the blast/collision/dodge hot paths. Validate with `MC_PROFILE` before/after.

## Verified baseline (static)

The original BASIC polled mouse 4x/tick. Current C adds redundant per-entity polls:

| Site | Where | Notes |
|---|---|---|
| `input_poll_fire()` -> `input_read_mouse()` | `src/input.c:112` (called by main wait loop + `src/main.c:461`) | idle-loop cost when waiting; ~1/frame when overloaded |
| Post-update polls (original BASIC positions) | `src/main.c:494, 506, 519` | keep in first pass |
| ABM update loop (per live ABM) | `src/entities.c:465` | redundant |
| Enemy update loop (per live enemy) | `src/entities.c:1419` | redundant |
| Explosion hit enemy kill (Phase 11) | `src/entities.c:1486` | redundant |
| Explosion hit flyer kill (Phase 11) | `src/entities.c:1503` | redundant |
| Dynamic redraw ABM/enemy/explosion loops (Phase 11) | `src/render.c:521, 529, 541` | redundant, scales with live entities |

## Execution rules (every step)

- Apply steps in the **Suggested order** section. Anchors below match the current (unmodified) sources; if you reorder, re-check anchors.
- After each step: run `./build.sh` from the project root (or `build.ps1` on Windows). Exit code must be 0.
- After each phase: run `./build_harness.sh benchtest` from the project root, then run the harness under the emulator per `docs/README.md`/skill testing docs. Do not pipe stdin to the emulator.
- For performance claims, compare `./build.sh -DMC_PROFILE` before/after and inspect `storage/PROFILE.DAT`.
- Do not hand-write lookup tables. Do not remove `sqrt8_8()`/`isqrt32()` (still used by launch scaling).

## Phase 5: Collision Y-gate (low risk) — do first [COMPLETE]

### Step 5.1 — enemy loop Y-gate

**File:** `src/entities.c`  
**Find this exact text:**

```c
                dx = (int32_t)g_enemies[e].x - ex;
                if (dx >= -h && dx <= h) {
                    dy = (int32_t)g_enemies[e].y - ey;
                    d2 = dx * dx + dy * dy;
                    if (d2 <= (int32_t)h2) {
```

**Replace with:**

```c
                dx = (int32_t)g_enemies[e].x - ex;
                if (dx >= -h && dx <= h) {
                    dy = (int32_t)g_enemies[e].y - ey;
                    if (dy < -(int32_t)h || dy > (int32_t)h) {
                        continue;
                    }
                    d2 = dx * dx + dy * dy;
                    if (d2 <= (int32_t)h2) {
```

**Build check:** `./build.sh` exits 0.

### Step 5.2 — flyer loop Y-gate

**File:** `src/entities.c`  
**Find this exact text:**

```c
                dx = (int32_t)fj->x - ex;
                if (dx >= -h && dx <= h) {
                    dy = (int32_t)fj->y - ey;
                    d2 = dx * dx + dy * dy;
                    if (d2 <= (int32_t)h2) {
```

**Replace with:**

```c
                dx = (int32_t)fj->x - ex;
                if (dx >= -h && dx <= h) {
                    dy = (int32_t)fj->y - ey;
                    if (dy < -(int32_t)h || dy > (int32_t)h) {
                        continue;
                    }
                    d2 = dx * dx + dy * dy;
                    if (d2 <= (int32_t)h2) {
```

**Build check:** `./build.sh` exits 0. Then run `./build_harness.sh benchtest` and the collision-relevant harnesses you touched behavior for.

## Phase 1: Remove redundant mid-frame mouse polls (low risk) [COMPLETE]

### Step 1.1a — remove enemy-kill poll

**File:** `src/entities.c`  
**Find this exact text:**

```c
                        entities_destroy_enemy(e);
                        if (g_mousePresent) {
                            input_read_mouse();
                        }
```

**Replace with:**

```c
                        entities_destroy_enemy(e);
```

**Build check:** `./build.sh` exits 0.

### Step 1.1b — remove flyer-kill poll

**File:** `src/entities.c`  
**Find this exact text:**

```c
                        flyer_kill(fi);
                        if (g_mousePresent) {
                            input_read_mouse();
                        }
```

**Replace with:**

```c
                        flyer_kill(fi);
```

**Build check:** `./build.sh` exits 0.

### Step 1.2a — remove ABM redraw poll

**File:** `src/render.c`  
**Find this exact text:**

```c
            neoGfxColour(3);
            neoGfxSolid(0);
            neoDrawLine(160, 196, g_abms[i].x, g_abms[i].y);
            if (g_mousePresent) {
                input_read_mouse();
            }
```

**Replace with:**

```c
            neoGfxColour(3);
            neoGfxSolid(0);
            neoDrawLine(160, 196, g_abms[i].x, g_abms[i].y);
```

**Build check:** `./build.sh` exits 0.

### Step 1.2b — remove enemy redraw poll

**File:** `src/render.c`  
**Find this exact text:**

```c
            render_draw_enemy_trail(i);
            if (g_mousePresent) {
                input_read_mouse();
            }
```

**Replace with:**

```c
            render_draw_enemy_trail(i);
```

**Build check:** `./build.sh` exits 0.

### Step 1.2c — remove explosion redraw poll

**File:** `src/render.c`  
**Find this exact text:**

```c
            render_blast_fill(g_explosions[i].x, g_explosions[i].y,
                              g_explosions[i].radius, 14);
            if (g_mousePresent) {
                input_read_mouse();
            }
```

**Replace with:**

```c
            render_blast_fill(g_explosions[i].x, g_explosions[i].y,
                              g_explosions[i].radius, 14);
```

**Build check:** `./build.sh` exits 0.

### Step 1.3a — remove ABM-update poll

**File:** `src/entities.c`  
**Find this exact text:**

```c
            if (g_mousePresent) {
                input_read_mouse();     /* .bsc line 1560 */
            }
```

**Replace with:** delete this block (nothing).

**Build check:** `./build.sh` exits 0.

### Step 1.3b — remove enemy-update poll

**File:** `src/entities.c`  
**Find this exact text:**

```c
            if (g_mousePresent) {
                input_read_mouse();     /* .bsc line 1362 */
            }
```

**Replace with:** delete this block (nothing).

**Build check:** `./build.sh` exits 0. Then run `./build_harness.sh benchtest` and verify trails/explosions/crosshair-fire still behave normally.

### Step 1.4 (optional, do NOT do in first pass) [DEFERRED/SKIPPED]

`src/main.c:494,506,519` mirror the original BASIC post-update polls. Leave them alone unless `MC_PROFILE` shows they matter after 1.1-1.3.

## Phase 2: Precompute blast half-widths (low risk, exact formula reuse) [COMPLETE]

**Do not hand-write a lookup table.** Use the existing staircase formula.

### Step 2.1 — add initializer and tables

**File:** `src/render.c`  
**Find this exact text (anchor just before `render_blast_fill`):**

```c
/* Fill the blast disc from the centre to the given radius with the
 * colour (colour 0 erases).  Emits one solid rect per group of rows
 * sharing a half-width; the rect set is idempotent over the already
 * painted interior, so expansion just repaints the disc. */
void render_blast_fill(int16_t x, int16_t y, int16_t radius, uint8_t colour)
{
```

**Replace with:**

```c
static int16_t blast_hw[17][BLAST_HW_ROWS];
static int16_t blast_m[17];
static uint8_t blast_hw_ready = 0;

static void blast_init_hw(void)
{
    uint8_t r;
    int16_t dx;
    int16_t dy;
    int16_t row;

    for (r = 0; r <= 16; ++r) {
        for (row = 0; row < BLAST_HW_ROWS; ++row) {
            blast_hw[r][row] = 0;
        }
        blast_m[r] = 0;
        dx = (int16_t)r;
        dy = 0;
        for (;;) {
            if (dy < BLAST_HW_ROWS && dx > blast_hw[r][dy]) {
                blast_hw[r][dy] = dx;
            }
            if (dx < BLAST_HW_ROWS && dy > blast_hw[r][dx]) {
                blast_hw[r][dx] = dy;
            }
            if (dy > blast_m[r]) {
                blast_m[r] = dy;
            }
            dy = (int16_t)(dy + 1);
            dx = (int16_t)((int16_t)r - dy * 3 / 8);
            if (dx < dy || dy > (int16_t)r) {
                break;
            }
        }
    }
    blast_hw_ready = 1;
}

/* Fill the blast disc from the centre to the given radius with the
 * colour (colour 0 erases).  Emits one solid rect per group of rows
 * sharing a half-width; the rect set is idempotent over the already
 * painted interior, so expansion just repaints the disc. */
void render_blast_fill(int16_t x, int16_t y, int16_t radius, uint8_t colour)
{
```

**Build check:** `./build.sh` exits 0.

### Step 2.2 — use precomputed hw/m in `render_blast_fill()`

**File:** `src/render.c`  
**Find this exact text:**

```c
    int16_t hw[BLAST_HW_ROWS];      /* half-width per row 0..radius */
    int16_t dx;
    int16_t dy;
    int16_t m;
    int16_t row;

    if (radius <= 0) {
        return;
    }
    for (row = 0; row < BLAST_HW_ROWS; ++row) {
        hw[row] = 0;
    }

    /* Walk the arcade staircase once, recording the widest offset per
     * row (direct points give rows +-dy, transposed give rows +-dx). */
    dx = radius;
    dy = 0;
    m = 0;
    for (;;) {
        if (dy < BLAST_HW_ROWS && dx > hw[dy]) {
            hw[dy] = dx;
        }
        if (dx < BLAST_HW_ROWS && dy > hw[dx]) {
            hw[dx] = dy;
        }
        if (dy > m) {
            m = dy;
        }
        dy = (int16_t)(dy + 1);
        dx = (int16_t)(radius - dy * 3 / 8);
        if (dx < dy || dy > radius) {
            break;
        }
    }
```

**Replace with:**

```c
    const int16_t *hw;
    int16_t m;
    int16_t row;

    if (radius <= 0) {
        return;
    }
    if ((uint16_t)radius > 16) {
        radius = 16;
    }
    if (!blast_hw_ready) {
        blast_init_hw();
    }
    hw = blast_hw[radius];
    m = blast_m[radius];
```

**Build check:** `./build.sh` exits 0. Then run `./build_harness.sh benchtest` and the explosion harness (`exptest`) and confirm blast shape is unchanged.

## Phase 4: Dodge cost reduction (medium risk, gameplay-verify) [DEFERRED - NOT COMPLETED]

**Do not add a LUT.** **Do not remove `sqrt8_8()`/`isqrt32()`** (still used for launch scaling).

### Step 4.1 — replace only the dodge magnitude computation

**File:** `src/entities.c`  
**Find this exact text:**

```c
    {
        int32_t spd8 = sqrt8_8((uint32_t)((int32_t)g_enemies[n].vx *
                                          g_enemies[n].vx +
                                          (int32_t)g_enemies[n].vy *
                                          g_enemies[n].vy)) >> 8;
        dodgeDx = (int16_t)((evadeDx[dir] * spd8) >> 8);
        dodgeDy = (int16_t)-((evadeDyUp[dir] * spd8) >> 8);
    }
    dodgeOn = 1;
```

**Replace with:**

```c
    {
        uint16_t ivx = (uint16_t)((g_enemies[n].vx < 0) ? -g_enemies[n].vx : g_enemies[n].vx);
        uint16_t ivy = (uint16_t)((g_enemies[n].vy < 0) ? -g_enemies[n].vy : g_enemies[n].vy);
        uint16_t hi = (ivx > ivy) ? ivx : ivy;
        uint16_t lo = (ivx > ivy) ? ivy : ivx;
        /* alpha-max-plus-beta-min: |v| ~= hi + 3/8*lo (8.8 units) */
        uint16_t mag = (uint16_t)(hi + (lo >> 2) + (lo >> 3));
        int32_t spd8 = (int32_t)(mag >> 8);

        dodgeDx = (int16_t)((evadeDx[dir] * spd8) >> 8);
        dodgeDy = (int16_t)-((evadeDyUp[dir] * spd8) >> 8);
    }
    dodgeOn = 1;
```

**Build check:** `./build.sh` exits 0. Then run `./build_harness.sh smarttest` (and benchtest) and verify smart missiles still dodge normally. Revert this step first if dodge behavior regresses.

## Phase 3 (defer) [DEFERRED]

Do not implement. The old draft's rect-merge rule overpaints the central band and does not save real draw calls. Revisit only after Phase 2 is measured.

## Phase 6 (defer) [DEFERRED]

Do not implement. Dirty-region filtering is incomplete without recording dirty rects at clear/restore sites and a full-redraw fallback. As drafted it would skip needed redraws.

## Phase 7 (profiling confirmation, no code change) [DEFERRED/PARTIAL]

- `storage/BLIT.ENABLE` is present in this workspace; confirm the runtime storage used by the emulator also has it.
- Compare `MC_PROFILE` builds before/after accepted phases (`./build.sh -DMC_PROFILE`, inspect `storage/PROFILE.DAT`).
- Restore `storage/HIGS` after harnesses that reach game over.

## Suggested order

1. Phase 5 (5.1-5.2)
2. Phase 1 (1.1a-1.3b), skip 1.4
3. Phase 2 (2.1-2.2)
4. Phase 4 (4.1) only after measuring
5. Re-measure with `MC_PROFILE`

## Non-goals / cautions

- Do not optimize by changing gameplay timing/semantics (SIM_TICK_CS, speeds, collision radius) without an explicit design decision.
- Do not trust hand-written lookup tables without generation/verification.
- Do not claim improvement without `MC_PROFILE` or harness evidence.
- Keep emulator launches several seconds apart.
- Generated artifacts (`*.nee`, `*.neo`, `*.map`, `*.o`) are not source.
