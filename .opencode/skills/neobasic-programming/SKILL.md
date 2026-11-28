---
name: NeoBasic Programming
description: >
  Write, tokenise, run, debug, and package NeoBasic (.bsc) programs for the
  Neo6502. Use for NeoBasic syntax, structured control flow, procedures,
  graphics/sprites/sound, file and USB I/O, inline 6502 assembler, SYS/MOS
  calls, makebasic/exec/nxmit tooling, emulator testing, and BASIC porting.
  For 6502 assembly-only or Ozmoo interpreter work, use neo6502-programming.
---

# NeoBasic Programming

NeoBasic is the structured BASIC interpreter in Neo6502 firmware: a 65C02 with
64K flat RAM, a 320x240 256-colour display, up to 128 sprites, tilemaps,
sound, and USB keyboard/mouse/joypad support. It is a modern, structured dialect —
line numbers are optional, and `PROC`/`CALL` replace `GOSUB`.

Source is plain text (`.bsc`), tokenised by `makebasic.zip` into `.bas`, which
the emulator or firmware runs. Optional packaging with `exec.zip` produces a
self-loading `.neo` executable.

## Routing

Read the smallest useful set of references before writing code:

| Task | Reference |
|------|-----------|
| Syntax, operators, variables, arrays, control flow, `PROC`/`CALL`, `DATA`, comments, preprocessor directives | `references/language.md` |
| Code that looks like Visual Basic / QBASIC / BBC BASIC: banned constructs and NeoBasic replacements | `references/antipatterns.md` |
| Built-in functions: math, strings, memory, time, `err`/`erl`, hardware input | `references/functions.md` |
| `PRINT`/`INPUT`, files, console, keyboard, joypad, mouse, events, serial/UART/I2C/SPI, `mos` | `references/io-hardware.md` |
| Drawing commands, sprites, tilemaps, palette, sound/noise/SFX, turtle graphics | `references/graphics-sound.md` |
| Inline assembler, `SYS`, `[]` word access, zero page, firmware API, memory map | `references/interop.md` |
| `makebasic`, `exec`, `nxmit`, emulator flags, `.neo` format, libraries, testing | `references/toolchain.md` |
| Scripted emulator runs, keyboard injection, screenshot decoding, palette/geometry | `references/emulator-scripting.md` |
| Before declaring code correct: dialect quirks, unverified doc claims, idiom checklist | `references/pitfalls.md` |
| Strict pre-tokenisation check: banned syntax, bare `PROC`/`CALL`, unknown keywords | `scripts/check_neobasic.py` |
| Scripted runtime check for a tokenised `.bas` | `scripts/neo_emulator_smoke.sh` |
| Screenshot-to-console decoder (no OCR) | `scripts/decode_neo_console.py` |
| Starting a new program | `templates/starter.bsc` |

All paths are relative to this skill directory. Upstream docs and firmware
source are linked in `references/toolchain.md`; when docs and firmware source
disagree, treat the firmware source (and an emulator run) as authoritative.

## Golden rules

1. **Write structured BASIC.** Use `PROC`/`CALL`, `IF`/`ELSE`/`ENDIF`,
   `DO`/`EXIT`/`LOOP`, `REPEAT`/`UNTIL`, and `WHILE`/`WEND`. `GOTO`/`GOSUB` are
   for porting only, and `RENUMBER` does not repair them. Every `PROC`
   definition and `CALL` includes parentheses, even with no arguments:
   `proc draw()` / `call draw()`, never `proc draw` / `call draw`.
2. **Keep source as `.bsc` text.** Line numbers are optional; auto-numbering
   starts at 100 in steps of 10. Use `'` comments. Run `makebasic` before the
   emulator — the emulator loads tokenised `.bas`, not text.
3. **Respect the type rules.** Comparisons yield `-1` (true) / `0` (false);
   use `true`/`false` in conditions. `/` is floating point, `\` is integer
   division, `%` is modulus. A `FOR` index must be integer and the step is
   only `+1` (`TO`) or `-1` (`DOWNTO`).
4. **Arrays are 0-based.** `DIM a(n)` gives indices `0..n`; use dimensions
   `0..254` (255 is rejected) and remember arrays cannot be procedure
   parameters.
5. **State is shared.** `CLS` clears the graphics screen but not sprites;
   `sprite clear` does that. Sprite 127 belongs to the turtle when turtle
   graphics is enabled. Console `INK` persists until changed.
6. **Make interop explicit.** `SYS address` passes BASIC variables `A`, `X`,
   `Y` to registers; `address[index]` is a 16-bit word at `address+2*index`.
   BASIC owns zero page `$10-$41`, so machine code may borrow it only during
   one `SYS`, not between calls.
7. **Verify by running.** Tokenise cleanly, load with `file@page`, and use the
   `exec` boot mode. Prefer `scripts/neo_emulator_smoke.sh` for text-output and
   input-flow checks instead of manual clicking. Test file I/O in the
   emulator's `storage/` directory. Do not trust undocumented or contested
   details without checking firmware source.

## Dialect guardrails

NeoBasic is **not** Visual Basic, QBASIC, or BBC BASIC. Never emit constructs
such as `open ... for input as #n`, `get #n`, `file(...)`, `inkey(n)`, named
`gosub`, `end if`, `print "x" to col,row`, `chr$(string$)`, `name$x[i]`,
`proc name` / `call name` without `()`, or `FOR ... STEP`. See
`references/antipatterns.md` for the exact replacements.
If a construct is not in the references or an upstream example, copy an
upstream `.bsc` example instead of inventing syntax.

## Quick start

`hello.bsc`:

```basic
'
'   Hello from NeoBasic
'
proc greet(who$)
    print "Hello, ";who$;"!"
endproc

name$ = "Neo6502"
call greet(name$)
for i = 1 to 3:print i;" ";:next:print
end
```

Tokenise and run:

```sh
python3 makebasic.zip hello.bsc -ohello.bas
../bin/neo hello.bas@page exec
```

On Windows use `python makebasic.zip ...` and `..\bin\neo.exe ...`. Plain
procedure parameters pass by value; use `ref` only when a procedure must write
back to the caller's variable. Copy `templates/starter.bsc` for a larger
skeleton with a main loop and procedures.

## Workflow

1. **Classify the task**: new program, feature addition, port from another
   BASIC, bug fix, or build/deploy tooling change.
2. **Read the relevant reference(s)** from the routing table, then inspect any
   existing `.bsc` files before editing.
3. **Write idiomatic `.bsc`**: main flow at the top, `end`, then procedures;
   comments for intent; no line numbers unless `RESTORE n` needs them.
4. **Check, then tokenise.** Run `scripts/check_neobasic.py source.bsc`, fix
   all findings, then tokenise with `makebasic.zip` and note the exact output
   `.bas` path.
5. **Run** in a fresh emulator process with `file@page exec`. `exec` sets the
   reset vector to `$806` but does not clear RAM; use `cold` (`$800`) for a
   monitor boot and `warm` (`$803`) only when testing retained memory. For
   scripted text checks, use `scripts/neo_emulator_smoke.sh`; see
   `references/emulator-scripting.md`.
6. **Package/deploy** with `exec.zip` (`.neo`) or `nxmit.zip` (serial upload),
   including `graphics.gfx` when the program uses tiles or sprites.
7. **Verify** with the checklist in `references/pitfalls.md`. If a claim
   marked UNVERIFIED affects the design, test it on the emulator or flag it;
   do not present it as fact.
8. **Summarise** what changed, the exact tokenise/run commands used, emulator
   output, and any remaining uncertainty. Do not commit or push unless asked.

## Tool commands

See `references/toolchain.md` for exact `makebasic`, emulator, `exec.zip`,
`nxmit.zip`, and `listbasic.zip` commands, loader suffixes, and the full
verification checklist. See `references/emulator-scripting.md` for scripted
keyboard injection, screenshot decoding, palette overrides, and emulator
cleanup.

## Working inside the neo6502-ozmoo repo

When writing BASIC that interacts with that repo's Neo target, load the
project-local `neo6502-programming` skill too. Its golden rules cover the
firmware adapter, console colour conventions (white on dark blue by default,
status-line inversion, quit restoring white on black), the `$ff00` API layer,
and build/emulator tests.
Do not change non-Neo targets; keep changes guarded by `TARGET_NEO6502` in
assembly or `$target == 'neo6502'` in Ruby, and never commit unasked.

## Further reading

Canonical upstream docs, wiki pages, example directories, and firmware source
are listed in `references/toolchain.md`. Treat firmware source plus an emulator
run as authoritative when docs disagree.
