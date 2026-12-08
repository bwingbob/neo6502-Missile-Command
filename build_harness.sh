#!/usr/bin/env bash
# Build the verification harnesses (tests/*.c) as standalone .neo programs.
#
# Usage from the project root:
#   ./build_harness.sh exptest benchtest ...
# BENCH_EXP_N=<n> overrides the bench blast count (-DBENCH_EXP).
#
# Each harness is compiled with the full game module set from src/
# (headers from include/), except main.c, which the flow harnesses pull
# in textually via ../src/main.c.  Artifacts land in tests/.
set -e
cd "$(dirname -- "${BASH_SOURCE[0]}")"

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
    for candidate in "$HOME/.local/bin/cl65" /tmp/neocskill/cc65/bin/cl65 "$HOME/cc65/bin/cl65"; do
        if [[ -x "$candidate" ]]; then
            if command -v readlink >/dev/null 2>&1; then
                readlink -f "$candidate" 2>/dev/null || printf '%s\n' "$candidate"
            else
                printf '%s\n' "$candidate"
            fi
            return 0
        fi
    done
    return 1
}

CL65BIN="$(find_cl65 || true)"
if [[ -z "$CL65BIN" ]]; then
    echo "ERROR: cl65 not found. Install cc65 or set CL65." >&2
    exit 1
fi

# A PREFIX-installed cc65 needs the include env vars; the binaries do not
# auto-detect this layout.
CL65DIR="$(dirname -- "$(dirname -- "$CL65BIN")")"
if [[ -d "$CL65DIR/share/cc65/include" ]]; then
    export CC65_INC="$CL65DIR/share/cc65/include"
    export CA65_INC="$CL65DIR/share/cc65/asminc"
fi

find_execzip() {
    if [[ -n "${NEO_EXECZIP:-}" && -f "${NEO_EXECZIP}" ]]; then
        printf '%s\n' "$NEO_EXECZIP"
        return 0
    fi
    local candidate
    for candidate in         "$PWD/../neo6502/exec.zip"         "$HOME/Documents/neo6502/exec.zip"         "$HOME/neo6502/exec.zip"; do
        if [[ -f "$candidate" ]]; then
            printf '%s\n' "$candidate"
            return 0
        fi
    done
    return 1
}

EXECZIP="$(find_execzip || true)"
if [[ -z "$EXECZIP" ]]; then
    echo "WARNING: exec.zip not found; harness .nee files will be built but not packaged." >&2
    echo "         Set NEO_EXECZIP=/path/to/exec.zip and re-run." >&2
fi

RT=.opencode/skills/neo6502-c-programming/vendor/Neo6502-programs
COMMON="src/game.c src/ui.c src/entities.c src/collide.c src/input.c \
src/render.c src/scenery.c src/sounds.c src/neo6502_api.c"
BENCH_FLAG=""
if [ -n "$BENCH_EXP_N" ]; then
    BENCH_FLAG="-DBENCH_EXP=$BENCH_EXP_N"
fi
for h in "$@"; do
    echo "== $h =="
    "$CL65BIN" \
        --lib-path $RT/Neo6502_nonelib \
        --lib-path $RT/Neo6502_libs \
        -I $RT/Neo6502inc \
        -I include \
        --static-locals -t none -C neo6502.cfg -O --cpu 65c02 \
        $BENCH_FLAG \
        -m tests/$h.map -o tests/$h.nee \
        tests/$h.c $COMMON $RT/Neo6502_libs/api.lib
    if [[ -n "$EXECZIP" ]]; then
        python3 "$EXECZIP" tests/$h.nee@800 run@800 -otests/$h.neo
    fi
done
echo ALL_BUILT
