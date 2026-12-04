#!/usr/bin/env bash
set -eu

# Locate the project from this script, so the build works from any directory
# and from either the Linux checkout or the Windows checkout (including WSL).
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
cd "$SCRIPT_DIR"

UNAME_S=$(uname -s 2>/dev/null || true)

case "$UNAME_S" in
    MINGW* | MSYS* | CYGWIN*) EMULATOR=neo.exe ;;
    *) EMULATOR=neo ;;
esac

wsl_windows=false
if [ -n "${WSL_INTEROP:-}" ] && command -v wslpath >/dev/null 2>&1; then
    windows_project=$(wslpath -w "$SCRIPT_DIR" 2>/dev/null || true)
    case "$windows_project" in
        [A-Za-z]:\\*) wsl_windows=true ;;
    esac
fi

# Allow the Neo6502 tool directory and Python interpreter to be overridden:
#   NEO6502_DIR=/path/to/neo6502 PYTHON=python3 ./build.sh
find_neotools() {
    if [ -n "${NEO6502_DIR:-}" ]; then
        candidates=("$NEO6502_DIR")
    else
        candidates=(
            "${HOME:-}/Documents/neo6502"
            "$SCRIPT_DIR/../neo6502"
            "${HOME:-}/Documents/Projects/neo6502"
            "${HOME:-}/neo6502"
        )
    fi

    for dir in "${candidates[@]}"; do
        if [ -f "$dir/makebasic.zip" ] && [ -f "$dir/$EMULATOR" ]; then
            if [ "$EMULATOR" = "neo" ] && [ ! -x "$dir/neo" ]; then
                continue
            fi
            if [ "$wsl_windows" = true ] && [ "$EMULATOR" = "neo.exe" ]; then
                windows_emulator=$(wslpath -w "$dir/neo.exe" 2>/dev/null || true)
                case "$windows_emulator" in
                    [A-Za-z]:\\*) ;;
                    *) continue ;;
                esac
            fi
            printf '%s\n' "$dir"
            return 0
        fi
    done

    return 1
}

if [ "$wsl_windows" = true ]; then
    EMULATOR=neo.exe
    if ! BINDIR=$(find_neotools); then
        EMULATOR=neo
        BINDIR=$(find_neotools) || BINDIR=
    fi
else
    BINDIR=$(find_neotools) || BINDIR=
fi

if [ -z "$BINDIR" ]; then
    echo "error: cannot find a usable Neo6502 tool directory." >&2
    echo "Expected makebasic.zip and a compatible emulator in one of:" >&2
    echo "  \$NEO6502_DIR" >&2
    echo "  ~/Documents/neo6502" >&2
    echo "  $SCRIPT_DIR/../neo6502" >&2
    echo "  ~/Documents/Projects/neo6502" >&2
    echo "  ~/neo6502" >&2
    exit 1
fi

if [ ! -f "$BINDIR/makebasic.zip" ]; then
    echo "error: $BINDIR/makebasic.zip not found." >&2
    exit 1
fi

python_ok() {
    "$1" -c "import sys; raise SystemExit(0 if sys.version_info[0] == 3 else 1)" \
        >/dev/null 2>&1
}

pick_python() {
    for candidate in "$@"; do
        if [ -f "$candidate" ] ||
           command -v "$candidate" >/dev/null 2>&1; then
            if python_ok "$candidate"; then
                printf '%s\n' "$candidate"
                return 0
            fi
        fi
    done
    return 1
}

if [ -z "${PYTHON:-}" ]; then
    # Prefer the project virtualenv, then a suitable system Python 3.
    case "$UNAME_S" in
        MINGW* | MSYS* | CYGWIN*)
            venv_candidates=(
                "$SCRIPT_DIR/.venv/Scripts/python.exe"
                "$SCRIPT_DIR/.venv/bin/python"
            )
            system_candidates=(python python3)
            ;;
        *)
            venv_candidates=("$SCRIPT_DIR/.venv/bin/python")
            system_candidates=(python3 python)
            ;;
    esac

    if ! PYTHON=$(pick_python "${venv_candidates[@]}"); then
        PYTHON=$(pick_python "${system_candidates[@]}") || PYTHON=
    fi
fi

if [ -z "${PYTHON:-}" ] || ! python_ok "$PYTHON"; then
    echo "error: no usable Python 3 interpreter found." >&2
    echo "Set PYTHON to a working Python 3 command." >&2
    exit 1
fi

if ! "$PYTHON" -c "from PIL import Image" >/dev/null 2>&1; then
    echo "error: $PYTHON cannot import Pillow (PIL)." >&2
    echo "Pillow is required by gfx_src/make_sprites.py and makeimg.zip." >&2
    echo "Install it for that interpreter, or run build.sh under WSL/Linux." >&2
    exit 1
fi

NEO="$BINDIR/$EMULATOR"
if [ ! -f "$NEO" ]; then
    echo "error: $NEO not found." >&2
    if [ "$EMULATOR" = "neo" ] && [ -f "$BINDIR/neo.exe" ]; then
        echo "Only the Windows neo.exe is present. Run this under Git Bash, or" >&2
        echo "point NEO6502_DIR at a directory containing the Linux emulator." >&2
    fi
    exit 1
fi

if [ "$EMULATOR" = "neo" ] && [ ! -x "$NEO" ]; then
    echo "error: $NEO is not executable." >&2
    echo "Run: chmod +x \"$NEO\"" >&2
    exit 1
fi

echo "Neo6502 tools: $BINDIR"
echo "Python: $PYTHON"

"$PYTHON" "$SCRIPT_DIR/.opencode/skills/neobasic-programming/scripts/check_neobasic.py" \
    --makebasic "$BINDIR/makebasic.zip" missile_command.bsc

if [ ! -f gfx_src/tile_16.png ]; then
    (cd gfx_src && "$PYTHON" "$BINDIR/createblanks.zip")
fi
"$PYTHON" gfx_src/make_sprites.py
(cd gfx_src && "$PYTHON" "$BINDIR/makeimg.zip")
cp gfx_src/graphics.gfx graphics.gfx
cp gfx_src/graphics.gfx storage/graphics.gfx

token_source=$(mktemp "$SCRIPT_DIR/.missile-command.XXXXXXXX.bsc")
trap 'rm -f "$token_source"' EXIT
"$PYTHON" "$SCRIPT_DIR/.opencode/skills/neobasic-programming/scripts/strip_basic_comments.py" \
    missile_command.bsc > "$token_source"
rm -f missile_command.bas
"$PYTHON" "$BINDIR/makebasic.zip" "$token_source" -omissile_command.bas
rm -f "$token_source"
trap - EXIT

if [ ! -s missile_command.bas ]; then
    echo "error: tokenising did not produce missile_command.bas." >&2
    exit 1
fi

echo "Launching: $NEO missile_command.bas@page exec"
"$NEO" missile_command.bas@page exec
