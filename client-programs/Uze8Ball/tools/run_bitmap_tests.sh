#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
OUT=$(mktemp -d "${TMPDIR:-/tmp}/uze8ball-bitmap-tests.XXXXXX")
trap 'rm -rf "$OUT"' EXIT
cc -std=gnu99 -O2 -Wall -Wextra -Werror -I"$ROOT/tools/host_stub" -I"$ROOT" \
 -DPOOL_SPI_BITMAP=1 -DPOOL_COMPACT_MODE13=1 -DPOOL_ROM_ONLY_BALL_RENDERER=1 \
 -DPOOL_USE_INTERNAL_STRIPE_ATLAS=0 -DPOOL_SMALL_BALL_ASSETS=1 -DPOOL_LOW_FLICKER_BALLS=1 \
 -DPOOL_TILE_BASE=128 -DPOOL_BALL_AZ_FRAMES=8 -DPOOL_BALL_TILT_FRAMES=4 -DSCROLLING=0 -DPOOL_DRAW_CUE_STICK=1 \
 "$ROOT/tools/test_spi_bitmap.c" "$ROOT/pool_table.c" "$ROOT/mode13_ball_assets.c" \
 "$ROOT/mode13_palette.c" "$ROOT/pool_math_tables.c" -o "$OUT/bitmap"
"$OUT/bitmap"
python3 "$ROOT/tools/gen_spi_table_art.py" --check
python3 "$ROOT/tools/gen_spi_ball_assets.py" --check

python3 "$ROOT/tools/gen_spi_overlay_assets.py" --check
