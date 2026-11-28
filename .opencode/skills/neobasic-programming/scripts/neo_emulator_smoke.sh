#!/usr/bin/env bash
# Scripted emulator check for a tokenised NeoBasic .bas program.
#
# Launches the emulator in its own process, waits for the SDL window by PID,
# optionally injects keyboard input with xdotool, captures the window, decodes
# the console text grid without OCR, and asserts expected strings.

set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"

BAS=""
EMULATOR="${NEO_SMOKE_EMULATOR:-/home/bob/Documents/neo6502/neo}"
DECODER="$SCRIPT_DIR/scripts/decode_neo_console.py"
FONT_HEADER="$SCRIPT_DIR/assets/font_5x7.h"
WORKDIR="${NEO_SMOKE_WORKDIR:-/tmp/opencode/neo-smoke}"
FG_RGB="${NEO_SMOKE_FG_RGB:-0,238,51}"
BG_RGB="${NEO_SMOKE_BG_RGB:-0,0,0}"
BOOT_DELAY="${NEO_SMOKE_BOOT_DELAY:-2}"
INPUT_DELAY="${NEO_SMOKE_INPUT_DELAY:-0.5}"
FINAL_DELAY="${NEO_SMOKE_FINAL_DELAY:-0.5}"
WINDOW_TIMEOUT="${NEO_SMOKE_WINDOW_TIMEOUT:-10}"
STORAGE=""

SENDS=()
KEYS=()
EXPECTS=()

usage() {
    cat <<'EOF'
Usage: neo_emulator_smoke.sh program.bas [options]

Options:
  --expect TEXT       Assert TEXT appears in the decoded console (repeatable)
  --send TEXT         Type TEXT into the emulator window, then press Return
  --key KEY           Press an xdotool key name, e.g. Return or Escape
  --storage DIR       Pass path:DIR to the emulator
  --emulator PATH     Override the emulator binary
  --font PATH         Override the 5x7 font header
  --workdir DIR       Output directory (default /tmp/opencode/neo-smoke)
  --fg-rgb R,G,B      Expected foreground colour
  --bg-rgb R,G,B      Expected background colour
  --boot-delay SEC    Seconds to wait after the window appears
  --input-delay SEC   Seconds to wait after each injected key/line
  --final-delay SEC   Seconds to wait before capturing
  --window-timeout SEC
                      Seconds to wait for the emulator window
  -h, --help          Show this help

Defaults can also be set with the corresponding NEO_SMOKE_* environment
variables. The fg/bg defaults match the local /home/bob/Documents/neo6502
emulator (green on black); pass --fg-rgb 255,241,232 --bg-rgb 29,43,83 for
the Ozmoo firmware console palette.

Example:
  neo_emulator_smoke.sh hello.bas --expect "HELLO FROM NEO"
EOF
}

die() {
    echo "ERROR: $*" >&2
    exit 1
}

require_command() {
    command -v "$1" >/dev/null 2>&1 || die "required command not found: $1"
}

require_file() {
    [[ -f "$1" ]] || die "required file not found: $1"
}

while (($#)); do
    case "$1" in
        --expect)
            (($# >= 2)) || die "--expect needs a value"
            EXPECTS+=("$2")
            shift 2
            ;;
        --expect=*)
            EXPECTS+=("${1#*=}")
            shift
            ;;
        --send)
            (($# >= 2)) || die "--send needs a value"
            SENDS+=("$2")
            shift 2
            ;;
        --send=*)
            SENDS+=("${1#*=}")
            shift
            ;;
        --key)
            (($# >= 2)) || die "--key needs a value"
            KEYS+=("$2")
            shift 2
            ;;
        --key=*)
            KEYS+=("${1#*=}")
            shift
            ;;
        --storage)
            (($# >= 2)) || die "--storage needs a value"
            STORAGE="$2"
            shift 2
            ;;
        --storage=*)
            STORAGE="${1#*=}"
            shift
            ;;
        --emulator)
            (($# >= 2)) || die "--emulator needs a value"
            EMULATOR="$2"
            shift 2
            ;;
        --font)
            (($# >= 2)) || die "--font needs a value"
            FONT_HEADER="$2"
            shift 2
            ;;
        --workdir)
            (($# >= 2)) || die "--workdir needs a value"
            WORKDIR="$2"
            shift 2
            ;;
        --fg-rgb)
            (($# >= 2)) || die "--fg-rgb needs a value"
            FG_RGB="$2"
            shift 2
            ;;
        --bg-rgb)
            (($# >= 2)) || die "--bg-rgb needs a value"
            BG_RGB="$2"
            shift 2
            ;;
        --boot-delay)
            (($# >= 2)) || die "--boot-delay needs a value"
            BOOT_DELAY="$2"
            shift 2
            ;;
        --input-delay)
            (($# >= 2)) || die "--input-delay needs a value"
            INPUT_DELAY="$2"
            shift 2
            ;;
        --final-delay)
            (($# >= 2)) || die "--final-delay needs a value"
            FINAL_DELAY="$2"
            shift 2
            ;;
        --window-timeout)
            (($# >= 2)) || die "--window-timeout needs a value"
            WINDOW_TIMEOUT="$2"
            shift 2
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        --)
            shift
            if (($#)); then
                [[ -z "$BAS" ]] || die "only one program.bas argument is allowed"
                BAS="$1"
                shift
            fi
            (($# == 0)) || die "unexpected arguments after --"
            ;;
        -*)
            die "unknown option: $1"
            ;;
        *)
            [[ -z "$BAS" ]] || die "only one program.bas argument is allowed"
            BAS="$1"
            shift
            ;;
    esac
done

[[ -n "$BAS" ]] || {
    usage >&2
    exit 2
}

require_command python3
require_command xdotool
require_command import
python3 -c 'import PIL' >/dev/null 2>&1 || die "Pillow is required by decode_neo_console.py"

require_file "$EMULATOR"
require_file "$DECODER"
require_file "$FONT_HEADER"
require_file "$BAS"
BAS="$(cd -- "$(dirname -- "$BAS")" && pwd)/$(basename -- "$BAS")"

if [[ -n "$STORAGE" ]]; then
    [[ -d "$STORAGE" ]] || die "storage directory not found: $STORAGE"
    STORAGE="$(cd -- "$STORAGE" && pwd)"
fi

mkdir -p "$WORKDIR"
WORKDIR="$(cd -- "$WORKDIR" && pwd)"
LOG="$WORKDIR/emulator.log"
SCREENSHOT="$WORKDIR/screen.png"
DECODED="$WORKDIR/decoded.txt"
rm -f "$LOG" "$SCREENSHOT" "$DECODED"

EMU_PID=""
WINDOW_ID=""

cleanup() {
    if [[ -n "$EMU_PID" ]] && kill -0 "$EMU_PID" 2>/dev/null; then
        kill "$EMU_PID" 2>/dev/null || true
        wait "$EMU_PID" 2>/dev/null || true
    fi
}
trap cleanup EXIT

ARGS=()
[[ -n "$STORAGE" ]] && ARGS+=("path:$STORAGE")
ARGS+=("${BAS}@page" exec)

echo "Starting $EMULATOR with ${BAS}@page exec"
"$EMULATOR" "${ARGS[@]}" >"$LOG" 2>&1 &
EMU_PID=$!

deadline=$((SECONDS + WINDOW_TIMEOUT))
while [[ -z "$WINDOW_ID" ]]; do
    WINDOW_ID="$(xdotool search --pid "$EMU_PID" 2>/dev/null | head -n 1 || true)"
    if [[ -z "$WINDOW_ID" ]]; then
        if ! kill -0 "$EMU_PID" 2>/dev/null; then
            tail -40 "$LOG" >&2 || true
            die "emulator exited before its window appeared"
        fi
        if ((SECONDS >= deadline)); then
            tail -40 "$LOG" >&2 || true
            die "emulator window did not appear within ${WINDOW_TIMEOUT}s"
        fi
        sleep 0.2
    fi
done

sleep "$BOOT_DELAY"

send_line() {
    xdotool windowactivate --sync "$WINDOW_ID"
    sleep 0.2
    xdotool type --delay 60 -- "$1"
    xdotool key Return
    sleep "$INPUT_DELAY"
}

press_key() {
    xdotool windowactivate --sync "$WINDOW_ID"
    sleep 0.2
    xdotool key --clearmodifiers "$1"
    sleep "$INPUT_DELAY"
}

for line in "${SENDS[@]}"; do
    send_line "$line"
done
for key in "${KEYS[@]}"; do
    press_key "$key"
done

sleep "$FINAL_DELAY"
import -window "$WINDOW_ID" "$SCREENSHOT"
python3 "$DECODER" --fg-rgb "$FG_RGB" --bg-rgb "$BG_RGB" \
    "$SCREENSHOT" "$FONT_HEADER" >"$DECODED"

failures=0
for expected in "${EXPECTS[@]}"; do
    if ! grep -Fq -- "$expected" "$DECODED"; then
        echo "FAIL: expected text not found: $expected" >&2
        failures=$((failures + 1))
    fi
done

if ((failures > 0)); then
    echo "--- decoded console ---" >&2
    cat "$DECODED" >&2
    echo "--- emulator log tail ---" >&2
    tail -40 "$LOG" >&2 || true
    exit 1
fi

echo "PASS: scripted NeoBasic emulator check"
echo "  screenshot: $SCREENSHOT"
echo "  decoded:    $DECODED"
echo "  log:        $LOG"
