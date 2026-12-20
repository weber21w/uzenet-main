#!/bin/sh
# Host-only controller planner; never linked into the cartridge.
set -eu
cd "$(dirname "$0")/.."
output=${1:-/tmp/uze8ball-match-planner.so}
cc -shared -fPIC -O2 -ffunction-sections -fdata-sections \
  -Itools/host_stub -I. -DVIDEO_MODE=13 -DPOOL_FAST_VISUALS=1 -DPHYSICS_MAX_SUBSTEPS=8 -DSCROLLING=0 \
  -DVRAM_TILES_H=24 -DSCREEN_TILES_H=24 -DSCREEN_TILES_V=17 -DVRAM_TILES_V=17 \
  -DMAX_SPRITES=24 -DRAM_TILES_COUNT=16 -DPOOL_RAM_TILE_BUDGET=16 \
  -DPOOL_COMPACT_MODE13=1 -DPOOL_ROM_ONLY_BALL_RENDERER=1 \
  -DPOOL_USE_INTERNAL_STRIPE_ATLAS=0 -DPOOL_BALL_AZ_FRAMES=8 -DPOOL_BALL_TILT_FRAMES=4 \
  -DPOOL_LOW_FLICKER_BALLS=1 -DPOOL_SMALL_BALL_ASSETS=1 -DPOOL_NO_AUDIO=1 \
  -DPOOL_CPU_PLAYER=1 -DPOOL_CPU_BANK_SHOTS=1 -DPOOL_CPU_COMBO_SHOTS=0 -DPOOL_UZENET=0 \
  tools/match_driver_planner.c tools/preview_host_runtime.c pool_math_tables.c \
  pool_ball_frames.c uze_billiards.c mode13_renderer.c mode13_ball_assets.c \
  mode13_palette.c pool_table.c -Wl,--gc-sections -lm -o "$output"
