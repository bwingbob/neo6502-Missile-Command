# NeoBasic language reference

Covers source form, data types, operators, variables, control flow, procedures,
libraries, `DATA`, and runtime errors. See `functions.md` for built-ins and
`io-hardware.md` / `graphics-sound.md` for I/O and drawing commands.

## Source form

- Source files are plain text, conventionally `.bsc` (`*.bas` is tokenised,
  `.neo` is packaged). Extensions are conventions, not enforced.
- Line numbers are optional. When a line does not begin with digits,
  `makebasic` assigns numbers starting at 100 in steps of 10; an explicit
  number switches subsequent auto-numbering to that value.
- Identifiers are case-insensitive and stored uppercase; letters, digits,
  `_` and `.` are allowed (`xHome`, `rtc.detect`, `name$`).
- `'` introduces a comment and is tokenised. The tokeniser also strips `//`
  comments. A line like `' hello world` becomes `' "hello world"`.
- Tokeniser-time directives at the start of a line:
  - `#define NAME replacement` — textual identifier substitution.
  - `#library` — subsequent lines become library code (line number 0).
  - `#nolibrary` — back to normal code; auto-numbering resets to 1000.
- `library` can also appear as an argument to `makebasic.zip`:
  `python makebasic.zip mylib.bsc library mainprogram.bsc`.

Typical program layout: main flow first, `end`, then procedures below it.
Libraries are placed at the very start and wrapped in `if false ... endif` so
their procedures are defined but not executed.

## Literals and types

- Integers: `42`, `-7`. Hex: `$ff`, `$C0`. Floating point: `3.14`.
- Strings: double-quoted, suffixed variable names (`name$`); `+` concatenates
  strings in most expression contexts (verify if mixing with numeric `+`).
- `true` is `-1`, `false` is `0`; comparisons return `-1` or `0`.
- No `%`/`@` integer suffix exists; integer vs float follows the expression.
- Numeric arrays hold numbers, string arrays hold strings; a name carries its
  type, and `DIM(n [,m])` declares arrays (one or two dimensions).

## Operators (precedence high to low)

| Precedence | Operators | Notes |
|-----------|-----------|-------|
| 4 | `*` `/` `\` `%` `>>` `<<` | `/` float divide, `\` integer divide, `%` modulus ignoring signs; shifts are logical |
| 3 | `+` `-` | numeric arithmetic; string concatenation for strings |
| 2 | `<` `<=` `>` `>=` `<>` `=` | return `-1` or `0` |
| 1 | `&` `\|` `^` | integer bitwise AND, OR, XOR |

Use parentheses freely. `not <term>` returns the logical inverse.

## Variables and arrays

- Assignment: `LET` is optional — `x = 1`, `name$ = "Ada"`.
- `DIM a(n)` allocates indices `0..n`; `DIM grid(w,h)` allocates a 2-D array.
  Documentation says up to 255; the implementation rejects a dimension of
  exactly 255, so stay at 254 or lower.
- Arrays cannot be passed as procedure parameters (`ref` does not help).
- `A`, `O`, `P`, `X`, and `Y` are pre-seeded in the identifier table because
  the inline assembler and `SYS` use them. Avoid them as general variables in
  programs with machine-code interop.
- Memory helpers: `alloc(n)` reserves bytes and returns the address;
  `peek(addr)` / `doke` / `deek` and `address[i]` handle bytes and 16-bit words
  (see `interop.md`). `himem` gives the first byte after BASIC's memory use;
  `page` gives the program base address.

## Control flow

### IF

```basic
if i = 3 then print "three"          ' single-line form
if i = 4: print "four": endif        ' multiline form, no THEN
if i = 6
    print "six"
else
    print "not six"
endif
```

`IF ... GOTO` does not work: use `IF ... THEN nn` for a line-number target.
Nested multiline `IF`s need one `ENDIF` each; `else if` chains are used in
upstream libraries but must be counted carefully.

### FOR / NEXT

```basic
for i = 1 to 8: print i;" ";: next: print
for i = 12 downto 8: print i;" ";: next
```

The index must be integer; the only steps are `+1` (`to`) and `-1` (`downto`).
`NEXT` has an optional index which must match the innermost active loop. It
cannot unwind nested loops out of order. Idiomatic code uses bare `next`.

### DO / EXIT / LOOP

```basic
i = 0
do
    i = i + 1: print i;" ";
    if i = 10 then exit
loop
```

### REPEAT / UNTIL and WHILE / WEND

```basic
i = 0
repeat
    print i;" ";: i = i + 1
until i = 10

i = 0
while i < 10
    print i;" ";: i = i + 1
wend
```

`until 0` / `until false` are common infinite-loop idioms. `EXIT` is only
valid inside `DO ... LOOP` (the firmware checks for a DO frame), so in
`REPEAT`/`WHILE` loops use a key or condition check to leave the loop.

### GOTO / GOSUB

`goto nn` and `gosub nn` / `return` exist for porting legacy BASIC only.
Prefer structured constructs; `renumber [start]` does not fix their targets.
The screen editor renumbers programs from 1 upward in steps of 1 and is not
compatible with programs that depend on line numbers.

## Procedures

```basic
i = 42
call do1()
call paramDemo("Paul",60,"Male",3)
print "i is still ";i
end

proc do1()
    print "In do1()"
    call do2()
endproc

proc do2()
    print "in do2()"
endproc

proc paramDemo(name$,age,sex$,count)
    print name$;" age ";age;" is ";sex$;
    local i
    for i = 1 to count: print " Hello!";: next
    print
endproc
```

- `proc NAME([ref] p1,p2,...) ... endproc`; `call NAME(...)`. Arguments must
  match the declaration in number and type. Plain parameters pass by value;
  use `ref` only when the procedure must write back.
- Always write the parentheses, including for zero-argument procedures:
  `proc draw()` ... `endproc` and `call draw()`. Never emit bare
  `proc draw` or `call draw`; upstream examples always use `()`.
- `ref p` declares a by-reference parameter so the procedure can write back
  to the caller's variable, e.g. `proc rtc.readtime(ref h,ref m,ref s)`.
- `local v1,v2$` saves variables on entry and restores them at `endproc`.
- Procedure names can include dots (`rtc.detect`). Parameters cannot be arrays.
- There is no runtime `DEF FN` in current NeoBasic; use `PROC`/`CALL`.
  `#define` is tokeniser-time text substitution, not a function definition.
- `CASE`/`WHEN` tokens exist in the token table but no implementation was
  found in the current firmware source and there are no upstream examples —
  avoid them unless an emulator test confirms behaviour.

## Libraries

A library is BASIC source stored with line numbers of 0. `NEW` does not remove
it, normal `LIST` does not show it (`LIST 0` does), and the line editor cannot
edit it. `RUN` does not skip it, so library code that should not execute is
wrapped in `if false ... endif`:

```basic
#library
'
'   My reusable routines
'
if false
proc myhw.dosomething(p1)
    ...
endproc
endif
#nolibrary
'
'   Main program: NEW removes this
'
c = 0
call myhw.dosomething(c)
```

`library` on its own (or the `makebasic` directive) converts existing lines to
line 0; running `library` without arguments undoes that and renumbers from
1000. Library code must not use `GOTO`/`GOSUB`.

## DATA / READ / RESTORE

```basic
for i = 1 to wallDepth
    read colour(i)
next
data 13,2,3,12,11,1

read speed(i),direction(i)
data 6,1,5,-1,4,1,5,-3,7,1
```

- `READ var,...` takes variables only; types must match the `DATA` entries.
  Strings in `DATA` must be quoted.
- `restore` resets the data pointer to the start; `restore line` seeks a line
  number. Use explicit line numbers if you need `RESTORE n` targets.

## Errors and aborting

- `stop` halts the program with an error; `assert expr[,msg]` errors when the
  expression is zero. `err` and `erl` report the current error number and line.
- `on error <handler code>` installs a handler: the implementation saves the
  remainder of that source line and runs it on error, e.g.
  `on error: print "Error ";err;" at ";erl: end`.
  Firmware source confirms the handler is cleared once invoked (no documented
  `RESUME`) and the 6502 stack is reset before entering it. No upstream `.bsc`
  uses `ON ERROR`, so still test recovery behaviour on the emulator.
- `mos command` executes a firmware command; `mos(command)` is the function
  form and returns a nonzero error code instead of raising a BASIC error.
