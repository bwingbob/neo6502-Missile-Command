#!/usr/bin/env bash
# Build a Neo6502 cc65 program and package it as a .neo executable.
#
# Requirements:
#   - cc65 (cl65) on PATH, or set CL65=/path/to/cl65
#   - PeteGollan's Neo6502-programs checkout (see ../scripts/setup-upstream.sh)
#   - Python 3 and exec.zip (set NEO_EXECZIP, or pass --no-package)
#
# Upstream locations searched, in order:
#   $NEO_C_ROOT
#   <skill>/vendor/Neo6502-programs
#   ~/.local/share/neo6502-c/Neo6502-programs
#   /tmp/neocskill/Neo6502-programs
#
# Usage: ./build.sh [--no-package] [--output NAME]

set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
SKILL="$(cd -- "$HERE/../.." && pwd)"
APP="main"
PACKAGE=1

while (($#)); do
    case "$1" in
        --no-package) PACKAGE=0; shift ;;
        --output) APP="$2"; shift 2 ;;
        -h|--help)
            sed -n '2,22p' "$0"
            exit 0
            ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done

find_root() {
    if [[ -n "${NEO_C_ROOT:-}" ]]; then
        printf '%s\n' "$NEO_C_ROOT"
        return 0
    fi
    local candidate
    for candidate in \
        "$SKILL/vendor/Neo6502-programs" \
        "$HOME/.local/share/neo6502-c/Neo6502-programs" \
        "/tmp/neocskill/Neo6502-programs"; do
        if [[ -d "$candidate/Neo6502_nonelib" && -d "$candidate/Neo6502_libs" ]]; then
            printf '%s\n' "$candidate"
            return 0
        fi
    done
    return 1
}

ROOT="$(find_root || true)"
if [[ -z "$ROOT" ]]; then
    cat >&2 <<'EOF'
ERROR: PeteGollan's Neo6502-programs checkout was not found.

Run:
  .opencode/skills/neo6502-c-programming/scripts/setup-upstream.sh

or set NEO_C_ROOT to the checkout directory (the one containing
Neo6502_nonelib, Neo6502_libs, Neo6502inc and HelloNeo6502-CC65).
EOF
    exit 1
fi

CL65="${CL65:-cl65}"
if ! command -v "$CL65" >/dev/null 2>&1; then
    echo "ERROR: cl65 not found. Install cc65 or set CL65." >&2
    exit 1
fi

echo "Using upstream: $ROOT"
VERSION="$("$CL65" --version 2>&1 | head -n 1 || true)"
echo "Using compiler: ${VERSION:-$CL65}"

"$CL65" \
    --lib-path "$ROOT/Neo6502_nonelib" \
    --lib-path "$ROOT/Neo6502_libs" \
    -I "$ROOT/Neo6502inc" \
    --static-locals \
    -t none \
    -C "$HERE/neo6502.cfg" \
    -O \
    --cpu 65c02 \
    -m "$HERE/$APP.map" \
    -o "$HERE/$APP.nee" \
    "$HERE/main.c" \
    "$HERE/neo6502_api.c" \
    "$ROOT/Neo6502_libs/api.lib"

echo "Built $HERE/$APP.nee"

if ((PACKAGE == 0)); then
    exit 0
fi

EXECZIP="${NEO_EXECZIP:-}"
if [[ -z "$EXECZIP" ]]; then
    for candidate in \
        "$SKILL/../../../../neo6502/exec.zip" \
        "$HERE/../../../../../../neo6502/exec.zip" \
        "$HOME/Documents/neo6502/exec.zip"; do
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

( cd "$HERE" && python3 "$EXECZIP" "$APP.nee@800" run@800 -o"$APP.neo" )
echo "Packaged $HERE/$APP.neo"
