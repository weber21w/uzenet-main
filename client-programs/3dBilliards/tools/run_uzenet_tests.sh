#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
OUT=$(mktemp -d "${TMPDIR:-/tmp}/uze8ball-net-tests.XXXXXX")
trap 'rm -rf "$OUT"' EXIT
python3 "$ROOT/tools/package_uze.py" --generate "$OUT" --profile host-fixture
COMMON="-std=gnu99 -O2 -Wall -Wextra -Werror -I$ROOT/tools/host_stub -I$ROOT -I$OUT -DVIDEO_MODE=13 -DSCROLLING=0 -DVRAM_TILES_H=24 -DSCREEN_TILES_H=24 -DSCREEN_TILES_V=17 -DVRAM_TILES_V=17 -DMAX_SPRITES=24 -DRAM_TILES_COUNT=16 -DPOOL_RAM_TILE_BUDGET=16 -DPOOL_COMPACT_MODE13=1 -DPOOL_ROM_ONLY_BALL_RENDERER=1 -DPOOL_USE_INTERNAL_STRIPE_ATLAS=0 -DPOOL_BALL_AZ_FRAMES=8 -DPOOL_BALL_TILT_FRAMES=4 -DPOOL_LOW_FLICKER_BALLS=1 -DPOOL_SMALL_BALL_ASSETS=1 -DPOOL_NO_AUDIO=1 -DPOOL_CPU_PLAYER=0 -DPOOL_UZENET=1 -DPOOL_HOST_PREVIEW=1"
cc $COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_uzenet.c" "$ROOT/tools/preview_host_runtime.c" \
  "$ROOT/pool_math_tables.c" "$ROOT/pool_ball_frames.c" "$ROOT/uze_billiards.c" \
  "$ROOT/mode13_renderer.c" "$ROOT/mode13_ball_assets.c" \
  "$ROOT/mode13_palette.c" "$ROOT/pool_table.c" \
  "$ROOT/network/vendor/un_minimal.c" "$ROOT/network/vendor/un_wire.c" \
  -Wl,--gc-sections -o "$OUT/network"
"$OUT/network"
cc -std=c99 -Wall -Wextra -Werror -I"$ROOT/tools/host_stub" \
  "$ROOT/tools/test_video_clock.c" -o "$OUT/clock"
"$OUT/clock"
python3 "$ROOT/tools/test_package_uze.py"
