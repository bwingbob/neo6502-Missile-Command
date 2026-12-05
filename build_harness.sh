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
export CC65_INC=$HOME/cc65/share/cc65/include
export CA65_INC=$HOME/cc65/share/cc65/asminc
RT=.opencode/skills/neo6502-c-programming/vendor/Neo6502-programs
COMMON="src/game.c src/ui.c src/entities.c src/collide.c src/input.c \
src/render.c src/scenery.c src/sounds.c src/neo6502_api.c"
BENCH_FLAG=""
if [ -n "$BENCH_EXP_N" ]; then
    BENCH_FLAG="-DBENCH_EXP=$BENCH_EXP_N"
fi
for h in "$@"; do
    echo "== $h =="
    ~/cc65/bin/cl65 -I $CC65_INC \
        --lib-path $RT/Neo6502_nonelib \
        --lib-path $RT/Neo6502_libs \
        -I $RT/Neo6502inc \
        -I include \
        --static-locals -t none -C neo6502.cfg -O --cpu 65c02 \
        $BENCH_FLAG \
        -m tests/$h.map -o tests/$h.nee \
        tests/$h.c $COMMON $RT/Neo6502_libs/api.lib
    python3 ../neo6502/exec.zip tests/$h.nee@800 run@800 -otests/$h.neo
done
echo ALL_BUILT
