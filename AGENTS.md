# Project instructions

This is a Neo6502 / NeoBasic project. `missile_command.bsc` is the source of
truth; `missile_command.bas`, `basic.tok`, and `memory.dump` are generated
artefacts and should not be edited by hand.

- For any NeoBasic/Neo6502 BASIC task — editing `.bsc`, porting, tokenising,
  or running in the emulator — call the `skill` tool with id
  `neobasic-programming` before writing or reviewing code. Follow its routing
  table and verification checklist.
- NeoBasic is not Visual Basic, QBASIC, or BBC BASIC. Never emit
  `open ... as #n`, `get #n`, `file(...)`, `inkey(n)`, named `gosub`,
  `end if`, `print "x" to col,row`, `chr$(string$)`, `name$x[i]`,
  `name.y[i]`, `FOR ... STEP`, or bare `proc Name` / `call Name`. Always use
  `()` in procedure definitions and calls, even with no arguments:
  `proc Name()` ... `endproc` and `call Name()`. Use `exists()`,
  `open input/output n,"file"`, `inkey$()`, `key(n)`, `cursor x,y`,
  `text ... to x,y`, `endif`, and parentheses `name$(i)`. See
  `.opencode/skills/neobasic-programming/references/antipatterns.md`.
- Check `.bsc` from the project root with:
  `python3 .opencode/skills/neobasic-programming/scripts/check_neobasic.py missile_command.bsc`
  Treat every finding as an error; `makebasic` alone does not reject unknown
  statement words or dialect mistakes.
- Tokenise from the project root with:
  `python3 /home/bob/Documents/neo6502/makebasic.zip missile_command.bsc -omissile_command.bas`
- Run from a fresh emulator with:
  `/home/bob/Documents/neo6502/neo missile_command.bas@page exec`
- For runtime text/output or keyboard-input claims, prefer the skill's scripted
  check:
  `.opencode/skills/neobasic-programming/scripts/neo_emulator_smoke.sh missile_command.bas --expect "EXPECTED TEXT"`.
  See `.opencode/skills/neobasic-programming/references/emulator-scripting.md`;
  never pipe program input to emulator stdin.
- After every `.bsc` edit, re-run the checker and tokenise command and fix all
  findings and tokeniser errors before reporting success.
- Emulator storage is the project `storage/` directory; put data files there
  and test file I/O there.
- Do not claim a program works until the checker and tokeniser are clean and it
  starts with `file@page exec`. Flag dialect quirks and unverified claims
  instead of guessing.
