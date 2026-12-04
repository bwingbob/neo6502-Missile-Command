# Toolchain, build, and packaging

## What is required

| Component | Purpose | Verified here |
|-----------|---------|----------------|
| `cl65` / cc65 | C compiler, assembler, linker | cc65 V2.19 Git 0264732, built in WSL |
| `Neo6502-programs` | `crt0.o`, `none.lib`, `api.lib`, headers, linker config | commit `3c7c1ea` (September 2025) |
| Python 3 | `exec.zip` packaging | yes |
| `exec.zip` | builds the self-loading `.neo` header | yes |
| Neo6502 emulator | runtime verification | Windows `neo.exe` |

cc65 is not an official Neo6502 target. The runtime replaces the device-specific
parts of `none.lib`, so the correct library paths are mandatory.

## Fetch the runtime

```sh
.opencode/skills/neo6502-c-programming/scripts/setup-upstream.sh
```

The default destination is `<skill>/vendor/Neo6502-programs`. On Windows:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .opencode\skills\neo6502-c-programming\scripts\setup-upstream.ps1
```

Both scripts clone `https://github.com/PeteGollan/Neo6502-programs.git` or run
`git pull --ff-only` in an existing checkout, then check for:

```text
Neo6502_nonelib/none.lib      # crt0.o, console/file drivers, cc65 "none" runtime
Neo6502_libs/api.lib          # API helper functions
Neo6502inc/neo6502.h          # API constants and macros
Neo6502inc/neo6502apilib.h    # api.lib prototypes
HelloNeo6502-CC65/neo6502.cfg # linker configuration used by the starter
Test-CC65-IO/                 # file and console I/O reference program
```

Set `NEO_C_ROOT` to that checkout when building. Relative paths work:

```sh
NEO_C_ROOT=../../vendor/Neo6502-programs ./build.sh
```

## Install cc65

### Debian/Ubuntu/WSL

Check the packaged version first:

```sh
sudo apt update && sudo apt install cc65
cl65 --version
```

If the distribution package is too old for the current runtime, build cc65 from
source (`https://github.com/cc65/cc65`) and put its `bin/` directory on `PATH`,
or set `CL65=/path/to/cl65`.

### Windows

Use a native `cl65.exe` if you have one; `build.ps1` uses it when it is on
`PATH`. Otherwise install cc65 inside WSL and let `build.ps1` delegate to
`build.sh`. The WSL delegation path is the one used for the verified builds in
this project.

`build.ps1` translates `NEO_C_ROOT` and `NEO_EXECZIP` from Windows to WSL paths
with `wsl wslpath -a` before invoking `build.sh`.

## Build command

The starter build is equivalent to:

```sh
cl65 \
    --lib-path "$ROOT/Neo6502_nonelib" \
    --lib-path "$ROOT/Neo6502_libs" \
    -I "$ROOT/Neo6502inc" \
    --static-locals \
    -t none \
    -C neo6502.cfg \
    -O \
    --cpu 65c02 \
    -m main.map \
    -o main.nee \
    main.c neo6502_api.c \
    "$ROOT/Neo6502_libs/api.lib"
```

Why each option matters:

- `--lib-path .../Neo6502_nonelib` finds `none.lib` and its `crt0.o`. Passing
  `-t none` alone would use cc65's stock `none` runtime, which does not know
  about the Neo6502 console or file API.
- `--lib-path .../Neo6502_libs` finds `api.lib`.
- `-I .../Neo6502inc` finds `neo6502.h` and `neo6502apilib.h`.
- `--static-locals` gives function locals static storage (smaller/faster) but
  makes functions non-reentrant. Drop it if you add recursion, interrupts, or
  multiple callers that must not share locals.
- `-t none` selects the generic 65C02 C runtime ABI.
- `-C neo6502.cfg` supplies the Neo6502 memory layout and constructor tables.
- `-O` enables optimisation; `--cpu 65c02` enables 65C02 instructions.
- `-m main.map` writes a map file for checking placement and stack usage.
- `api.lib` must come after the objects that reference it.

Do not add the firmware repo's include directories or source files. The firmware
is an RP2040 program that implements the API; the 6502 side only talks to
`$FF00`.

## Linker configuration

`templates/starter/neo6502.cfg` is copied from PeteGollan's
`HelloNeo6502-CC65/neo6502.cfg`. Its important properties:

```text
STARTADDRESS = $0800
ZP           = $0000-$00FF
RAM          = $0800-$F5FF   ($EE00 bytes)
__STACKSIZE__ = $0400        (1 KB)
```

Code, rodata, data and bss are linked into the single `RAM` area. If you add a
custom config, keep `STARTUP`, `LOWCODE`, `ONCE`, `CODE`, `RODATA`, `DATA`, and
`BSS` segments plus the `CONDES` constructor/destructor tables, or `crt0` will
not initialise the program.

Check the map after a build:

```sh
grep -E 'STARTUP|CODE|RODATA|DATA|BSS|__STACKSIZE__' main.map | head -n 20
```

The exact addresses depend on program size; the load address should remain
`$0800`.

## Package with exec.zip

`main.nee` is a raw cc65 binary. The emulator expects a container with a header:

```sh
python3 /path/to/exec.zip main.nee@800 run@800 -omain.neo
```

- `main.nee@800` is the input file and its **load** address.
- `run@800` is the **exec** address stored in the header.
- `-omain.neo` is the output file.

Inspect the header with any hex viewer; it records load `$0800` and exec
`$0800` for the starter. `exec.zip` also accepts multiple file/address pairs
when a program needs data files loaded at fixed addresses.

## Run

```sh
neo main.neo
```

The `.neo` header tells the emulator where to load and where to start, so no
suffix is needed.

Do **not** use:

```sh
neo main.nee                 # no header, not a valid .neo payload
neo main.neo@800 cold        # treats the packaged file as a raw binary and
                             # loads the .neo header bytes at $0800
```

`@page`, `cold`, `warm`, and `exec` are loader controls for raw BASIC or monitor
images. For BASIC the usual form is `program.bas@page exec`; for a packaged C
program use the filename alone.

## Emulator storage

The emulator maps its SD card to the working directory or to a directory passed
with `path:`:

```sh
neo path:/path/to/storage main.neo
```

On Windows the project's emulator uses the repository `storage/` directory.
Files written by `fopen(..., "w")` appear there. Keep test data files in
`storage/`; do not write into the skill directory.

## Troubleshooting

| Symptom | Likely cause |
|---------|--------------|
| `cl65: cannot open 'none.lib'` | wrong `--lib-path` or `NEO_C_ROOT` |
| `crt0.o` missing / undefined `_write`, `_read`, `_open` | linked stock `none` runtime instead of `Neo6502_nonelib/none.lib` |
| undefined `apiKeyWait` | `api.lib` not passed or passed before the object files |
| program loads but prints garbage / resets | wrong linker config, stack overlap, or a bad function pointer |
| emulator shows nothing | ran `.nee`, used `@800 cold`, or packaged with the wrong load address |
| program does not return to BASIC | custom `crt0`/linker config, or `main` returned into uninitialised memory |
| `cl65 --version` looks empty | some versions write version text to stderr; redirect `2>&1` |

## File layout used by the starter

```text
templates/starter/
  main.c              application
  neo6502_api.h       typed wrappers and constants
  neo6502_api.c       wrapper implementations
  neo6502.cfg         linker config
  build.sh            Linux/WSL build + exec.zip packaging
  build.ps1           Windows native/WSL wrapper
  smoke-test.ps1      verified example of neo_c_smoke.ps1
  .gitignore          generated artefacts
```

Generated `*.nee`, `*.neo`, `*.map`, `*.o`, `screen*.png`, and `storage/` files
are build/run artefacts. Do not edit them by hand and do not commit them.
