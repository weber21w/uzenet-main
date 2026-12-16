#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
OUT=$(mktemp -d "${TMPDIR:-/tmp}/uze8ball-features.XXXXXX")
trap 'rm -rf "$OUT"' EXIT
cc -DPHYSICS_MAX_SUBSTEPS=8 -std=gnu99 -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections \
 -I"$ROOT/tools/host_stub" -I"$ROOT" -DPOOL_SPI_BITMAP=1 -DPOOL_HOST_PREVIEW=1 \
 -DPOOL_COMPACT_MODE13=1 -DPOOL_ROM_ONLY_BALL_RENDERER=1 -DPOOL_USE_INTERNAL_STRIPE_ATLAS=0 \
 -DPOOL_SMALL_BALL_ASSETS=1 -DPOOL_LOW_FLICKER_BALLS=1 -DPOOL_TILE_BASE=128 \
 -DPOOL_BALL_AZ_FRAMES=8 -DPOOL_BALL_TILT_FRAMES=4 -DSCROLLING=0 -DPOOL_DRAW_CUE_STICK=1 -DPOOL_NO_AUDIO=1 \
 "$ROOT/tools/test_iter54_features.c" "$ROOT/uze_billiards.c" "$ROOT/pool_ball_frames.c" \
 "$ROOT/pool_table.c" "$ROOT/mode13_ball_assets.c" "$ROOT/mode13_palette.c" "$ROOT/pool_math_tables.c" \
 -Wl,--gc-sections -o "$OUT/features"
"$OUT/features"
