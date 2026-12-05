# Pitfalls, dialect quirks, and idiom checklist

Run through this before calling NeoBasic code correct. Items marked
**UNVERIFIED** conflict between upstream docs, example comments, and firmware
source; test on the emulator or flag the uncertainty.

## Control flow

| Pitfall | Rule |
|---------|------|
| `GOTO`/`GOSUB` | Porting only. Use `PROC`/`CALL`, `IF`, loops. `RENUMBER` does not fix their targets; the screen editor renumbers from 1 in steps of 1. |
| `IF ... GOTO` | Does not work. Use `IF ... THEN nn` or a multiline `IF`. |
| `FOR` index | Must be integer. Step is only `+1` (`to`) or `-1` (`downto`); no arbitrary `STEP`. |
| `NEXT` | Bare `next` is idiomatic. An index must match the current loop; nested loops cannot be unwound out of order. |
| `EXIT` | Only valid inside `DO ... LOOP` (firmware checks for a DO frame). For `REPEAT`/`WHILE`, leave via a condition or key check. |
| `CLEAR` | Resets stack, strings, variables, sprites and the sprite layer. Never call it inside a loop, subroutine, or procedure — those contexts are forgotten. |
| `ON ERROR` | One-shot: firmware source clears the handler, resets the 6502 stack, then runs the rest of the `ON ERROR` line. No documented `RESUME`; no upstream `.bsc` uses it, so test recovery. |
| `CASE`/`WHEN` | Tokens exist in the token table but no implementation was found in current firmware source, and there are no upstream examples. Avoid unless tested. |

## Data and variables

- `DIM a(n)` is 0-based (`0..n`); docs say up to 255 but implementation
  rejects a dimension of 255 — stay at 254 or lower.
- Arrays cannot be procedure parameters, even with `ref`.
- `DATA` strings must be quoted; `READ` needs variables of matching type;
  `RESTORE n` needs genuine line numbers.
- Comparisons return `-1` / `0`; use `true` / `false` rather than assuming `1`.
- `/` is floating point (`22/7 = 3.142857`), `\` is integer (`22\7 = 3`).
- String/number mixing in expressions can coerce; prefer explicit `str$`,
  `val`, and `isval` guards.
- `A`, `O`, `P`, `X`, `Y` are special for inline assembly and `SYS`.
- There is no runtime `DEF FN`; `#define` is tokeniser-only substitution.
- **Procedure variables are global unless declared with `local`.** A
  helper's `count`, `i`, `n` or `found` clobbers the caller's variable of
  the same name — and the caller may be the main loop. Every `.bsc` proc
  that uses working variables declares them (`local i,count,...`);
  ported or generated procs must do the same. (Found while porting the
  game to C: the BASIC oracle's procs corrupted the frame loop until
  locals were added.)
- `^` (power) with a negative base raises Out Of Range on the emulator
  (`pow()` in the maths coprocessor). Square with multiplication —
  `dx*dx`, never `dx^2` — for possibly-negative values.
- `str$(clockv/4)` pads whole floats as `23.000000`; convert with `\`
  (`clockv\4`) or build numbers with `str$(n)` only on integers.

## Input, output, and state

- `CLS` clears the graphics screen **not** sprites; use `sprite clear`.
- Sprite 127 is the turtle while turtle graphics is active.
- Sprites overlap using XOR drawing — artefacts are expected; don't build
  visual logic on overlapping pixels.
- Sprite rendering is software: many sprites slow the machine.
- Console `INK` and graphics `INK` state persist until cleared/changed.
- `wait cs` uses hundredths of a second; `time()` also returns hundredths.
  **UNVERIFIED**: sound duration docs say centiseconds, a firmware source
  comment says milliseconds.
- `inkey$()` is non-blocking and returns `""` when empty — poll it in a loop;
  use `time()` or `event()` to avoid a hard `wait`.
- `open input` errors on a missing file; use `exists(file$)` first.
- `print line` / `input line` need strings only, use LF, and are not
  interchangeable with binary `print #` / `input #`.
- **UNVERIFIED**: docs write `print line #ch.var`, implementation uses commas
  (`print line #4,a$,b$`). Use commas.
- Keyboard-emulated joypad button mappings differ between docs, example
  comments, and current firmware; verify before publishing mappings.

## Assembly interop

- Inline assembler requires two passes for forward labels; reset `p = mem`
  each pass and set `o = i * 3`.
- `lsr a` style forms are rejected — use `lsr` (also `rol`, `asl`, `ror`,
  `inc`, `dec`).
- Never use a BASIC keyword as an inline label (`loop1`, not `loop`).
- `SYS` passes registers from variables `A`, `X`, `Y`; it saves only critical
  zero-page state. Code must preserve the rest itself.
- `address[i]` is a 16-bit word at `address+2*i`, index 0..127 — not a byte
  array.
- BASIC owns zero page `$10-$41`; borrow only during one `SYS`, never between
  calls. Allocate private ZP downwards from `$ff`.

## Toolchain

- The emulator loads tokenised `.bas`, never `.bsc` text. Tokenise with
  `python3 makebasic.zip source.bsc -oprogram.bas` (`-o` is one argument).
- Run `python3 scripts/check_neobasic.py source.bsc` before `makebasic`;
  tokenisation alone does not reject unknown statement words or dialect
  mistakes.
- Start a fresh emulator process for each test. `file@page exec` sets the
  reset vector to `$806` and does not clear RAM; `warm` (`$803`) explicitly
  retains memory and can hide initialisation bugs; `cold` (`$800`) boots to
  the monitor.
- Prefer `scripts/neo_emulator_smoke.sh` for runtime text checks. It injects
  SDL keys with `xdotool`, captures the window, and decodes pixels against the
  font; do not pipe input to emulator stdin. See `emulator-scripting.md`.
- Missing graphics show up as blank/wrong images: include `gload` or
  `graphics.gfx@ffff` and confirm indexes (0-127 tiles, 128-191 16x16 sprites,
  192-255 32x32 sprites).
- Emulator storage is the `storage/` directory, not a real disk. Package with
  `exec.zip` for `.neo`, upload with `nxmit.zip` for hardware.
- Current `nxmit.py` and firmware common header use 230400 baud; the serial
  wiki still quotes 460 kbps. Use 230400 unless your release differs.

## Good habits

- Main code at the top, `end`, then procedures beneath; libraries at the very
  top with `#library` / `#nolibrary` and an `if false ... endif` wrapper.
- Comment intent with `'`, use named procedures for repeated logic, use
  `local` for temporary variables inside procedures, and `ref` for outputs.
- Always include `()` on procedure definitions and calls, even when empty:
  `proc draw()` / `call draw()`. Bare `proc draw` / `call draw` is a dialect
  mistake for generated code, even if the tokeniser tolerates it.
- Prefer `event()`/`time()` for animation over busy `wait` loops.
- Test after every tokenisation, and keep checked-in `.bsc` as the source of
  truth rather than the generated `.bas`.
