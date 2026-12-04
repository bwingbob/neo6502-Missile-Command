#!/usr/bin/env bash
# Fetch or update PeteGollan's Neo6502-programs cc65 runtime.
#
# The checkout provides crt0.o/none.lib, api.lib, and the neo6502*.h headers.
# It is vendored into this skill by default so builds are reproducible.
#
# Usage:
#   scripts/setup-upstream.sh [DEST]
#
# Environment:
#   NEO_C_ROOT  destination checkout (overrides DEST and the vendor default)
#   NEO_C_REPO  git URL (default https://github.com/PeteGollan/Neo6502-programs.git)

set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
SKILL="$(cd -- "$SCRIPT_DIR/.." && pwd)"
REPO="${NEO_C_REPO:-https://github.com/PeteGollan/Neo6502-programs.git}"
DEST="${1:-${NEO_C_ROOT:-$SKILL/vendor/Neo6502-programs}}"

say() { printf '%s\n' "$*"; }
die() { printf 'ERROR: %s\n' "$*" >&2; exit 1; }

command -v git >/dev/null 2>&1 || die "git is required"

if [[ -d "$DEST/.git" ]]; then
    say "Updating $DEST"
    git -C "$DEST" pull --ff-only
elif [[ -e "$DEST" ]]; then
    die "$DEST exists but is not a git checkout; remove it or choose another DEST"
else
    say "Cloning $REPO into $DEST"
    mkdir -p "$(dirname -- "$DEST")"
    git clone --depth 1 "$REPO" "$DEST"
fi

for part in Neo6502_nonelib Neo6502_libs Neo6502inc HelloNeo6502-CC65; do
    [[ -d "$DEST/$part" ]] || die "checkout is missing $part; upstream layout changed"
done
[[ -f "$DEST/Neo6502_nonelib/none.lib" ]] || die "checkout is missing none.lib"
[[ -f "$DEST/Neo6502_libs/api.lib" ]] || die "checkout is missing api.lib"

say "Ready: $DEST"
say "Pass NEO_C_ROOT='$DEST' to build.sh, or set it in the environment."
