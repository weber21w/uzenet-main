#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
OUT=$(mktemp -d "${TMPDIR:-/tmp}/pool-break-tests.XXXXXX")
trap 'rm -rf "$OUT"' EXIT
cc -std=gnu99 -O2 -Wall -Wextra -ffunction-sections -fdata-sections \
 -I"$ROOT/tools/host_stub" -I"$ROOT" -DVIDEO_MODE=13 -DPOOL_FAST_VISUALS=1 -DPOOL_SPI_BITMAP=1 \
 -DPOOL_COMPACT_MODE13=1 -DPOOL_ROM_ONLY_BALL_RENDERER=1 -DPOOL_USE_INTERNAL_STRIPE_ATLAS=0 \
 -DPOOL_BALL_AZ_FRAMES=8 -DPOOL_BALL_TILT_FRAMES=4 -DPOOL_LOW_FLICKER_BALLS=1 \
 -DPOOL_NO_AUDIO=1 -DPOOL_CPU_PLAYER=0 -DPHYSICS_MAX_SUBSTEPS=8 \
 "$ROOT/tools/test_break_power.c" "$ROOT/pool_ball_frames.c" \
 "$ROOT/pool_math_tables.c" -Wl,--gc-sections -lm -o "$OUT/power"
"$OUT/power"
