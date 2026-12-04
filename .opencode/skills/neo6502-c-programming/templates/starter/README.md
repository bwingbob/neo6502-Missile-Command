# Neo6502 cc65 starter

A minimal C program for the Neo6502, built with cc65 against PeteGollan's
`Neo6502-programs` runtime (`none.lib`, `api.lib`, `crt0.o`) and packaged as a
`.neo` executable with `exec.zip`.

## Files

| File | Purpose |
|------|---------|
| `main.c` | The program: console output, a graphics layer demo, controller read, key wait. |
| `neo6502_api.h` | Typed firmware API declarations, command-block macros, constants missing from the upstream headers. |
| `neo6502_api.c` | Thin wrappers for system, console, graphics, sprites, controller, mouse, sound, and blitter calls. |
| `neo6502.cfg` | cc65 linker configuration copied from PeteGollan's `HelloNeo6502-CC65` example. |
| `build.sh` | Linux/WSL build and `.neo` packaging. |
| `build.ps1` | Windows wrapper: native `cl65.exe` or WSL `build.sh`. |
| `smoke-test.ps1` | Windows scripted emulator check: decode the console and assert the starter's output. |

Generated `*.nee`, `*.neo`, `*.map`, `*.o`, and `screen*.png` files are ignored
by `.gitignore`.

## Build

Linux or WSL:

```sh
NEO_C_ROOT=/path/to/Neo6502-programs \
CL65=/path/to/cl65 \
NEO_EXECZIP=/path/to/exec.zip \
./build.sh
```

If `NEO_C_ROOT` is unset the script looks in `../../vendor/Neo6502-programs`,
`~/.local/share/neo6502-c/Neo6502-programs`, and
`/tmp/neocskill/Neo6502-programs`. Run
`../../scripts/setup-upstream.sh` to fetch the upstream checkout.

Windows PowerShell:

```powershell
$env:NEO_C_ROOT = 'C:\src\Neo6502-programs'
$env:NEO_EXECZIP = 'C:\src\neo6502\exec.zip'
.\build.ps1
```

If `cl65` is not on `PATH`, `build.ps1` delegates to `build.sh` in WSL.
`--no-package` / `-NoPackage` stops after producing the raw `.nee` binary.

## Run

```sh
neo main.neo
```

The `.neo` header records load address `$0800` and exec address `$0800`, so
`neo main.neo` starts the program directly. Do **not** use
`neo main.neo@800 cold`: `@800` treats the packaged file as a raw binary and
skips the `.neo` header.

In the emulator, place data files in the project `storage/` directory and pass
`path:/path/to/storage` if needed. The program waits for a key, then returns
to NeoBASIC.

## Expected output

At 53x30 console size:

```text
Neo6502 C starter
cc65 + none.lib + api.lib

Firmware API: 1.0.0
Console: 53x30

Pad bits: $00
Press a key to return.
```

A green outlined/filled rectangle and the text `graphics text` are drawn on the
320x240 graphics layer. Console prints after that would overwrite the affected
pixel cells, so draw graphics after console text.

## Scripted check

On Windows, after `main.neo` exists:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\smoke-test.ps1
```

This starts the emulator, captures the window, decodes the 53x30 console, and
asserts `Neo6502 C starter`, `Firmware API: 1.0.0`, and `Console: 53x30`. See
`../../scripts/neo_c_smoke.ps1` for options such as `-Key space` and
`-Storage DIR`. The Linux/X11 equivalent is `../../scripts/neo_c_smoke.sh`; it is
present but has not been run end-to-end here.

## Extending

Add firmware calls to `neo6502_api.h`/`.c` using the command-block pattern, or
call the upstream `api.lib` helpers (`apiGetSysTimer16`, `apiDelay10ms`,
`apiKeyWait`, ...) directly. See the skill references for the API map, graphics
and sprite details, and the list of wrappers that have not been runtime-tested.
