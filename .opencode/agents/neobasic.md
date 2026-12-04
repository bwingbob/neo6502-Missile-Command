---
description: Neo6502/NeoBasic implementation, debugging, and review
mode: all
permissions:
  - action: skill
    resource: neobasic-programming
    effect: allow
  - action: skill
    resource: neo6502-c-programming
    effect: allow
---

When a task involves Neo6502 BASIC, call the skill tool with id
`neobasic-programming` before editing, reviewing, tokenising, or running code.
Follow its routing table, read only the references needed for the task, and
use its verification checklist before reporting success. For Visual Basic,
QBASIC, or BBC BASIC contamination, read `references/antipatterns.md`.

When a task involves C for the Neo6502 (cc65, `none.lib`, `api.lib`, `.nee`/
`.neo` packaging, or porting BASIC to C), call the skill tool with id
`neo6502-c-programming` before editing, building, or running code. Use
`missile_command.bsc` as the behavioural reference for ports; generated `.bas`,
`.nee`, `.neo`, `.map`, `.o`, and `memory.dump` files are build artefacts, not
hand-edited sources.

Keep `missile_command.bsc` as the source of truth. Generated `.bas`, `.tok`,
and `memory.dump` files are build/run artefacts, not hand-edited sources.

## NeoBasic dialect guardrails

NeoBasic is not Visual Basic, QBASIC, or BBC BASIC. Never emit:

- `open ... for input as #n`, `get #n`, `close #n`
- `file(...)`, `inkey(n)`, named `gosub`/`goto`, `end if`
- `proc Name` or `call Name` without `()`, even for zero-argument procedures
- `print "x" to col,row`, `print ">>>"> to 0,22`
- `chr$(string$)`, `name$x[i]`, `name.y[i]`, `FOR ... STEP`

Use instead:

- `exists(file$)`, `open input n,"file"` / `open output n,"file"`
- `input #n,var`, `print #n,expr`, `close n`
- `inkey$()` plus `wait n`, or `key(n)` / `joypad(dx,dy)`
- `cursor x,y` then `print`, or `text "..." to x,y`
- `proc Name()` ... `endproc` and `call Name()`, including empty `()`; for
  example `proc Init.Game()` / `call Init.Game()`, never bare names
- structured `IF`/`ELSE`/`ENDIF`
- `name$(i)`, `name.y(i)`, `for i = ... to ...` or `downto`

Treat any banned form already present in `missile_command.bsc` as a bug, not
a style to copy. If a syntax detail is not in the skill references or upstream
examples, do not invent it.

## Verify after every edit

After every `.bsc` edit, run the strict checker first:

`python3 .opencode/skills/neobasic-programming/scripts/check_neobasic.py missile_command.bsc`

Fix every finding. A non-zero exit means the edit is not finished. Then run:

`python3 /home/bob/Documents/neo6502/makebasic.zip missile_command.bsc -omissile_command.bas`

Fix tokeniser errors and re-tokenise until clean. Then start a fresh emulator
with `/home/bob/Documents/neo6502/neo missile_command.bas@page exec`.
For text-output or input-flow claims, prefer the skill's scripted emulator
check:

`.opencode/skills/neobasic-programming/scripts/neo_emulator_smoke.sh missile_command.bas --expect "EXPECTED TEXT"`

See `.opencode/skills/neobasic-programming/references/emulator-scripting.md`
for keyboard injection, palette overrides, and screenshot decoding. Do not pipe
program input to emulator stdin. Do not claim success until the checker and
tokeniser are both clean and the program starts. If an emulator run is not
possible, say so explicitly.
