#!/bin/bash
set -e

BINDIR="/home/bob/Documents/neo6502"
PROJECTDIR="/home/bob/Documents/Projects/neo_missle_cmd"
SKILLDIR="$PROJECTDIR/.opencode/skills/neobasic-programming"

cd "$PROJECTDIR"

python3 "$SKILLDIR/scripts/check_neobasic.py" missile_command.bsc

if [ ! -f gfx_src/tile_16.png ]; then
    (cd gfx_src && python3 "$BINDIR/createblanks.zip")
fi
python3 gfx_src/make_sprites.py
(cd gfx_src && python3 "$BINDIR/makeimg.zip")
cp gfx_src/graphics.gfx graphics.gfx
cp gfx_src/graphics.gfx storage/graphics.gfx

python3 "$BINDIR/makebasic.zip" missile_command.bsc -omissile_command.bas
"$BINDIR/neo" missile_command.bas@page exec
