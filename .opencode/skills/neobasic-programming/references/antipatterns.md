# Anti-patterns: Visual Basic / QBASIC / BBC BASIC contamination

NeoBasic resembles other BASICs but is not source-compatible. Small models often
fall back to VB/QBASIC/BBC forms. Before writing or reviewing `.bsc`, scan for
the **Never** column and replace it with the **Use** column. If a construct is
not listed, copy an upstream example from `examples/basic/` rather than
guessing.

| Never emit (other dialects) | Use in NeoBasic | Why |
|-----------------------------|-----------------|-----|
| `open "HIGS" for input as #1` | `open input 4,"HIGS"` | NeoBasic uses `open input\|output [channel],"file"`. |
| `get #1, 1, highscore$` | `input #4,highscore` | Typed binary reads are `input #ch,var,...`. |
| `print #1, str$(score)` | `print #4,score` | `print #ch,expr,...` writes typed values; no `as #`. |
| `close #1` | `close 4` | `close [handle]` takes the numeric channel. |
| `if file("HIGS") then ...` | `if exists("HIGS") then ...` | There is no `file()` function; use `exists(file$)`. |
| `k = inkey(8)` / `i = inkey(8)` | `wait 8: k$ = inkey$()` or `k$ = inkey$()` | `inkey$()` is non-blocking and returns a string; `wait cs` adds delay. |
| Held-key input via `inkey(n)` | `key(n)` or `joypad(dx,dy)` | `key(n)` uses USB HID scancodes; `joypad` returns button bits. |
| `print "A" to x,18` | `cursor x,18: print "A"` | Console positioning is `cursor x,y`; `to` is a graphics modifier. |
| `print "M" to col,abs(y)` | `text "M" to col,abs(y)` | Graphics text uses the `text` command with `to`. |
| `print ">>>"> to 0,22` | `cursor 0,22: print ">>>"` | `>` is not a print operator. |
| `gosub SpawnMissile` / `goto Label` | `call SpawnMissile()` / structured `IF` | `goto`/`gosub` need numeric line numbers and are porting-only. |
| `proc Show.Title` / `proc draw` | `proc Show.Title()` / `proc draw()` | Always include `()` in procedure definitions, even with no parameters. |
| `call Show.Title` / `call draw` | `call Show.Title()` / `call draw()` | Always include `()` in calls, even with no arguments. |
| `end if` | `endif` | The token is `ENDIF` (one word). |
| `else if` chains with mismatched closers | nested `if ... else ... endif` | Upstream uses `else if`, but small models often miscount `ENDIF`s. |
| `chr$(building$(col))` where `building$(col)` is a string | `print building$(col);` | `chr$` takes a number; use `val()` first if conversion is intended. |
| `missile$x[col]` | `missile$(col)` | `$` suffixes the name; indexing uses parentheses. |
| `missile.y[col]` | `missile.y(col)` | Array indexes always use parentheses; dots in names are fine. |
| `dim missile$x(40)` | `dim missile$(40)` | String array names end in `$`. |
| `address[i]` used as a byte/number array | `address[i]` only for 16-bit words | `[]` is word access at `address + 2*i`; arrays use `()`. |
| `for i = 1 to 10 step 2` | `for i = 1 to 10` or `for i = 10 downto 1` | FOR steps are only `to` (+1) and `downto` (-1). |
| `if x = 1 then goto 100` | `if x = 1 then 100` or multiline `IF` | `IF ... GOTO` does not work. |

## Quick pre-flight check

- [ ] No `as #`, `get #`, `file(`, `inkey(`, `end if`, `print ... to col,row`,
      `[` indexing (outside word access), or `STEP`.
- [ ] Every `if` has a matching `endif`; every `proc` has `endproc`.
- [ ] Every `proc` definition and `call` has `()`, including zero-argument ones.
- [ ] File I/O guards input files with `exists()` and does not mix binary
      `print #`/`input #` with `print line`/`input line`.
- [ ] `makebasic.zip` tokenises the source without errors.
- [ ] `neo program.bas@page exec` starts the program from a fresh emulator.

See `toolchain.md` for exact tokenise/run commands and `pitfalls.md` for the
full correctness checklist.
