#!/usr/bin/env bash
# Build the Missile Command C port and package it as mc.neo.
#
# Layout: sources in src/, headers in include/, this script and the
# neo6502.cfg linker config in the project root.
#
# Requirements:
#   - cc65 (cl65) on PATH, in /tmp/neocskill/cc65/bin, or set CL65
#   - PeteGollan's Neo6502-programs checkout (see the skill's setup-upstream
#     scripts); vendored into .opencode/skills/neo6502-c-programming/vendor
#   - Python 3 and exec.zip (set NEO_EXECZIP, or pass --no-package)
#
# Usage: ./build.sh [--no-package] [--dist]
#
# --dist also assembles a distribution: dist/msl-cmd/ containing the
# packaged mc.neo and the sprite bank graphics.gfx (plus a short
# README.txt), zipped to dist/msl-cmd.zip.

set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
APP="mc"
PACKAGE=1
DIST=0

while (($#)); do
    case "$1" in
        --no-package) PACKAGE=0; shift ;;
        --dist) DIST=1; shift ;;
        -h|--help)
            sed -n '2,16p' "$0"
            exit 0
            ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done

if ((DIST == 1 && PACKAGE == 0)); then
    echo "ERROR: --dist requires packaging; drop --no-package." >&2
    exit 2
fi

SOURCES=(
    src/main.c
    src/game.c
    src/entities.c
    src/collide.c
    src/input.c
    src/render.c
    src/scenery.c
    src/ui.c
    src/sounds.c
    src/neo6502_api.c
)

# MC_EXTRA_FLAGS adds verbatim compiler flags (e.g. "-DMC_PROFILE -DMC_DEBUG").
CFLAGS_EXTRA=()
if [[ -n "${MC_EXTRA_FLAGS:-}" ]]; then
    for f in $MC_EXTRA_FLAGS; do
        CFLAGS_EXTRA+=("$f")
    done
fi

find_root() {
    if [[ -n "${NEO_C_ROOT:-}" ]]; then
        printf '%s\n' "$NEO_C_ROOT"
        return 0
    fi
    local candidate
    for candidate in \
        "$ROOT/.opencode/skills/neo6502-c-programming/vendor/Neo6502-programs" \
        "$HOME/.local/share/neo6502-c/Neo6502-programs" \
        "/tmp/neocskill/Neo6502-programs"; do
        if [[ -d "$candidate/Neo6502_nonelib" && -d "$candidate/Neo6502_libs" ]]; then
            printf '%s\n' "$candidate"
            return 0
        fi
    done
    return 1
}

find_cl65() {
    if [[ -n "${CL65:-}" ]]; then
        if command -v readlink >/dev/null 2>&1; then
            readlink -f "$CL65" 2>/dev/null || printf '%s\n' "$CL65"
        else
            printf '%s\n' "$CL65"
        fi
        return 0
    fi
    if command -v cl65 >/dev/null 2>&1; then
        local found
        found="$(command -v cl65)"
        if command -v readlink >/dev/null 2>&1; then
            readlink -f "$found" 2>/dev/null || printf '%s\n' "$found"
        else
            printf '%s\n' "$found"
        fi
        return 0
    fi
    local candidate
    for candidate in /tmp/neocskill/cc65/bin/cl65 "$HOME/cc65/bin/cl65"; do
        if [[ -x "$candidate" ]]; then
            printf '%s\n' "$candidate"
            return 0
        fi
    done
    return 1
}

ROOTRUNTIME="$(find_root || true)"
if [[ -z "$ROOTRUNTIME" ]]; then
    cat >&2 <<'EOF'
ERROR: PeteGollan's Neo6502-programs checkout was not found.

Run one of:
    ./.opencode/skills/neo6502-c-programming/scripts/setup-upstream.sh
    powershell -NoProfile -ExecutionPolicy Bypass -File \
        .opencode\skills\neo6502-c-programming\scripts\setup-upstream.ps1

or set NEO_C_ROOT to the checkout directory.
EOF
    exit 1
fi

CL65BIN="$(find_cl65 || true)"
if [[ -z "$CL65BIN" ]]; then
    echo "ERROR: cl65 not found. Install cc65 or set CL65." >&2
    exit 1
fi

# A PREFIX-installed cc65 (e.g. ~/cc65/bin/cl65 with
# ~/cc65/share/cc65/{include,asminc}) needs the include env vars; the
# binaries do not auto-detect this layout.
CL65DIR="$(dirname -- "$(dirname -- "$CL65BIN")")"
if [[ -d "$CL65DIR/share/cc65/include" ]]; then
    export CC65_INC="$CL65DIR/share/cc65/include"
    export CA65_INC="$CL65DIR/share/cc65/asminc"
fi

echo "Using upstream: $ROOTRUNTIME"
"$CL65BIN" \
    --lib-path "$ROOTRUNTIME/Neo6502_nonelib" \
    --lib-path "$ROOTRUNTIME/Neo6502_libs" \
    -I "$ROOTRUNTIME/Neo6502inc" \
    -I "$ROOT/include" \
    --static-locals \
    -t none \
    -C "$ROOT/neo6502.cfg" \
    -O \
    --cpu 65c02 \
    "${CFLAGS_EXTRA[@]}" \
    -m "$ROOT/$APP.map" \
    -o "$ROOT/$APP.nee" \
    "${SOURCES[@]}" \
    "$ROOTRUNTIME/Neo6502_libs/api.lib"

echo "Built $ROOT/$APP.nee"

if ((PACKAGE == 0)); then
    exit 0
fi

EXECZIP="${NEO_EXECZIP:-}"
if [[ -z "$EXECZIP" ]]; then
    for candidate in \
        "$ROOT/../neo6502/exec.zip" \
        "$HOME/Documents/neo6502/exec.zip" \
        "$HOME/neo6502/exec.zip"; do
        if [[ -f "$candidate" ]]; then
            EXECZIP="$candidate"
            break
        fi
    done
fi
if [[ -z "$EXECZIP" || ! -f "$EXECZIP" ]]; then
    echo "WARNING: exec.zip not found; $APP.nee is built but not packaged." >&2
    echo "         Set NEO_EXECZIP=/path/to/exec.zip and re-run." >&2
    exit 0
fi

( cd "$ROOT" && python3 "$EXECZIP" "$APP.nee@800" run@800 -o"$APP.neo" )
echo "Packaged $ROOT/$APP.neo"

if ((DIST == 0)); then
    exit 0
fi

# Distribution: dist/msl-cmd/ with the executable and the sprite bank
# (the game loads graphics.gfx from the emulator's storage root, so the
# zip unpacks to a folder that can serve as the storage path, e.g.
#   neo path:dist/msl-cmd dist/msl-cmd/mc.neo
# or the folder contents dropped into an existing storage directory).
DISTDIR="$ROOT/dist/msl-cmd"
rm -rf "$ROOT/dist"
mkdir -p "$DISTDIR"
cp "$ROOT/$APP.neo" "$DISTDIR/"
cp "$ROOT/storage/graphics.gfx" "$DISTDIR/"
if [[ -f "$ROOT/storage/BLIT.ENABLE" ]]; then
    cp "$ROOT/storage/BLIT.ENABLE" "$DISTDIR/"
fi
cat > "$DISTDIR/README.txt" <<'EOF'
Missile Command (Neo6502, C) - distribution
===========================================

mc.neo        the game
graphics.gfx  the sprite bank (17 sprites) the game loads at start
BLIT.ENABLE   optional marker (blitter cache is on by default)

Keep these files together in this subdirectory: the game looks for
graphics.gfx in its storage root, and keeping them here means this
graphics.gfx cannot overwrite (or be overwritten by) another game's
graphics.gfx already installed on the drive.

Real hardware: copy this whole folder to the root of the Neo6502's
drive and load the game from NeoBASIC, e.g.

    LOAD "MSL-CMD/MC.NEO"

The game locates graphics.gfx inside its own folder by itself (reported
working on real hardware from the msl-cmd subdirectory), and a game
over saves HIGS into the folder too, so nothing leaks to the drive root.

Emulator: point the storage path at this folder and run the game:

    neo path:<this-folder> <this-folder>/mc.neo

Controls: mouse to aim, click or Z to fire ABMs, ESC to quit
(Ctrl+ESC leaves the emulator).
EOF
( cd "$ROOT/dist" && python3 -m zipfile -c msl-cmd.zip msl-cmd )
echo "Packaged $ROOT/dist/msl-cmd.zip"
