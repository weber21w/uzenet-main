#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
OUT=$(mktemp -d "${TMPDIR:-/tmp}/uze8ball-geometry.XXXXXX")
trap 'rm -rf "$OUT"' EXIT
for bitmap in 0 1; do
cc -DPHYSICS_MAX_SUBSTEPS=8 -std=gnu99 -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections \
 -I"$ROOT/tools/host_stub" -I"$ROOT" -DVIDEO_MODE=13 -DSCROLLING=0 \
 -DMAX_SPRITES=24 -DPOOL_COMPACT_MODE13=1 -DPOOL_ROM_ONLY_BALL_RENDERER=1 \
 -DPOOL_NO_AUDIO=1 -DPOOL_LOW_FLICKER_BALLS=1 -DSCREEN_TILES_V=17 \
 -DPOOL_SPI_BITMAP=$bitmap -DPOOL_TILE_BASE=128 -DPOOL_REFERENCE_2D_ART=1 \
 "$ROOT/tools/test_pocket_geometry.c" "$ROOT/pool_table.c" \
 "$ROOT/tools/preview_host_runtime.c" -Wl,--gc-sections -o "$OUT/geometry"
"$OUT/geometry"
done
cc -DPHYSICS_MAX_SUBSTEPS=8 -std=gnu99 -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections \
 -I"$ROOT/tools/host_stub" -I"$ROOT" -DPOOL_COMPACT_MODE13=1 -DPOOL_NO_AUDIO=1 \
 "$ROOT/tools/test_contact_energy.c" -Wl,--gc-sections -o "$OUT/contacts"
"$OUT/contacts"
