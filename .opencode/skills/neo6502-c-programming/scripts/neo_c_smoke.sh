#!/usr/bin/env bash
# Scripted emulator check for a packaged Neo6502 C program (.neo).
#
# Launches the emulator in its own process, waits for its SDL window, captures
# the window, decodes the console text grid without OCR, and asserts expected
# strings.  This is the C counterpart of the NeoBasic skill's smoke script.
#
# Requirements: Linux/WSL with X11, xdotool, ImageMagick `import`, Python 3,
# Pillow, and a working Neo6502 emulator binary.
#
# Note: the author has only run the equivalent Windows PowerShell script
# (neo_c_smoke.ps1) on this project so far.  Treat this X11 script as
# UNVERIFIED until it has been run end-to-end on a Linux host.

set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
SKILL="$(cd -- "$SCRIPT_DIR/.." && pwd)"
BAS=""
EMULATOR="${NEO_SMOKE_EMULATOR:-${NEO_EMULATOR:-}}"
DECODER="${NEO_C_DECODER:-$SKILL/../neobasic-programming/scripts/decode_neo_console.py}"
FONT_HEADER="${NEO_C_FONT:-$SKILL/../neobasic-programming/assets/font_5x7.h}"
WORKDIR="${NEO_SMOKE_WORKDIR:-/tmp/opencode/neo-c-smoke}"
FG_RGB="${NEO_SMOKE_FG_RGB:-204,204,204}"
BG_RGB="${NEO_SMOKE_BG_RGB:-0,0,68}"
X0="${NEO_SMOKE_X0:-27}"
Y0="${NEO_SMOKE_Y0:-60}"
CW="${NEO_SMOKE_CW:-18}"
CH="${NEO_SMOKE_CH:-24}"
BOOT_DELAY="${NEO_SMOKE_BOOT_DELAY:-3}"
INPUT_DELAY="${NEO_SMOKE_INPUT_DELAY:-0.5}"
FINAL_DELAY="${NEO_SMOKE_FINAL_DELAY:-0.5}"
WINDOW_TIMEOUT="${NEO_SMOKE_WINDOW_TIMEOUT:-10}"
STORAGE=""

KEYS=()
EXPECTS=()

usage() {
    cat <<'EOF'
Usage: neo_c_smoke.sh program.neo [options]

Options:
  --expect TEXT       Assert TEXT appears in the decoded console (repeatable)
  --key KEY           Press an xdotool key name, e.g. space or Escape
  --storage DIR       Pass path:DIR to the emulator
  --emulator PATH     Override the emulator binary
  --decoder PATH      Override decode_neo_console.py
  --font PATH         Override the 5x7 font header
  --workdir DIR       Output directory (default /tmp/opencode/neo-c-smoke)
  --fg-rgb R,G,B      Expected foreground colour (default 204,204,204)
  --bg-rgb R,G,B      Expected background colour (default 0,0,68)
  --x0 N --y0 N       Console origin in the screenshot (default 27/60)
  --cw N --ch N       Character cell size in pixels (default 18/24)
  --boot-delay SEC    Seconds to wait after the window appears
  --input-delay SEC   Seconds to wait after each injected key
  --final-delay SEC   Seconds to wait before capturing
  --window-timeout SEC
                      Seconds to wait for the emulator window
  -h, --help          Show this help

The program must be a packaged .neo file; run it as `neo app.neo`, not
`neo app.neo@800 cold`.  The fg/bg and geometry defaults match the Windows
emulator at scale=3 with white-on-dark-blue console colours.

Example:
  neo_c_smoke.sh main.neo --expect "Neo6502 C starter" --key space
EOF
}

die() { echo "ERROR: $*" >&2; exit 1; }
need_cmd() { command -v "$1" >/dev/null 2>&1 || die "required command not found: $1"; }
need_file() { [[ -f "$1" ]] || die "required file not found: $1"; }

while (($#)); do
    case "$1" in
        --expect) (($# >= 2)) || die "--expect needs a value"; EXPECTS+=("$2"); shift 2 ;;
        --expect=*) EXPECTS+=("${1#*=}"); shift ;;
        --key) (($# >= 2)) || die "--key needs a value"; KEYS+=("$2"); shift 2 ;;
        --key=*) KEYS+=("${1#*=}"); shift ;;
        --storage) (($# >= 2)) || die "--storage needs a value"; STORAGE="$2"; shift 2 ;;
        --storage=*) STORAGE="${1#*=}"; shift ;;
        --emulator) (($# >= 2)) || die "--emulator needs a value"; EMULATOR="$2"; shift 2 ;;
        --decoder) (($# >= 2)) || die "--decoder needs a value"; DECODER="$2"; shift 2 ;;
        --font) (($# >= 2)) || die "--font needs a value"; FONT_HEADER="$2"; shift 2 ;;
        --workdir) (($# >= 2)) || die "--workdir needs a value"; WORKDIR="$2"; shift 2 ;;
        --fg-rgb) (($# >= 2)) || die "--fg-rgb needs a value"; FG_RGB="$2"; shift 2 ;;
        --bg-rgb) (($# >= 2)) || die "--bg-rgb needs a value"; BG_RGB="$2"; shift 2 ;;
        --x0) X0="$2"; shift 2 ;;
        --y0) Y0="$2"; shift 2 ;;
        --cw) CW="$2"; shift 2 ;;
        --ch) CH="$2"; shift 2 ;;
        --boot-delay) BOOT_DELAY="$2"; shift 2 ;;
        --input-delay) INPUT_DELAY="$2"; shift 2 ;;
        --final-delay) FINAL_DELAY="$2"; shift 2 ;;
        --window-timeout) WINDOW_TIMEOUT="$2"; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        --) shift; (($#)) || die "missing program.neo after --"; BAS="$1"; shift ;;
        -*) die "unknown option: $1" ;;
        *) [[ -z "$BAS" ]] || die "only one program.neo argument is allowed"; BAS="$1"; shift ;;
    esac
done

[[ -n "$BAS" ]] || { usage >&2; exit 2; }

need_cmd python3
need_cmd xdotool
need_cmd import
python3 -c 'import PIL' >/dev/null 2>&1 || die "Pillow is required by decode_neo_console.py"
if [[ -z "$EMULATOR" ]]; then
    for candidate in \
        "$SKILL/../../../../neo6502/neo" \
        "$HOME/Documents/neo6502/neo" \
        "/usr/local/bin/neo" \
        "/opt/neo6502/neo"; do
        if [[ -x "$candidate" ]]; then
            EMULATOR="$candidate"
            break
        fi
    done
fi
[[ -n "$EMULATOR" ]] || die "emulator not found; set NEO_SMOKE_EMULATOR or pass --emulator"
need_file "$EMULATOR"
need_file "$DECODER"
need_file "$FONT_HEADER"
need_file "$BAS"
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
ARGS+=("$BAS")

echo "Starting $EMULATOR with $BAS"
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

for key in "${KEYS[@]}"; do
    xdotool windowactivate --sync "$WINDOW_ID"
    sleep 0.2
    xdotool key --clearmodifiers "$key"
    sleep "$INPUT_DELAY"
done

sleep "$FINAL_DELAY"
import -window "$WINDOW_ID" "$SCREENSHOT"
python3 "$DECODER" \
    --x0 "$X0" --y0 "$Y0" --cw "$CW" --ch "$CH" \
    --fg-rgb "$FG_RGB" --bg-rgb "$BG_RGB" \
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

echo "PASS: scripted Neo6502 C emulator check"
echo "  screenshot: $SCREENSHOT"
echo "  decoded:    $DECODED"
echo "  log:        $LOG"
