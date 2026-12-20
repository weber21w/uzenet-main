#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
OUT=$(mktemp -d "${TMPDIR:-/tmp}/pool-host-tests.XXXXXX")
trap 'rm -rf "$OUT"' EXIT
STUB="$ROOT/tools/host_stub"
COMMON="-std=gnu99 -O2 -Wall -Wextra -I$STUB -I$ROOT -DVIDEO_MODE=13 -DPOOL_FAST_VISUALS=1 -DPHYSICS_MAX_SUBSTEPS=8 -DSCROLLING=0 -DVRAM_TILES_H=24 -DSCREEN_TILES_H=24 -DSCREEN_TILES_V=17 -DVRAM_TILES_V=17 -DMAX_SPRITES=24 -DRAM_TILES_COUNT=16 -DPOOL_COMPACT_MODE13=1 -DPOOL_ROM_ONLY_BALL_RENDERER=1 -DPOOL_USE_INTERNAL_STRIPE_ATLAS=0 -DPOOL_BALL_AZ_FRAMES=8 -DPOOL_BALL_TILT_FRAMES=4 -DPOOL_LOW_FLICKER_BALLS=1 -DPOOL_NO_AUDIO=1 -DPOOL_CPU_PLAYER=0"
mkdir -p "$OUT"

sh "$ROOT/tools/run_geometry_tests.sh"
sh "$ROOT/tools/run_feature_tests.sh"

cc $COMMON "$ROOT/tools/test_iter17_rails.c" "$ROOT/uze_billiards.c" -o "$OUT/rails"
"$OUT/rails"

cc $COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter17_cue.c" "$ROOT/pool_math_tables.c" "$ROOT/uze_billiards.c" \
  -Wl,--gc-sections -o "$OUT/cue"
"$OUT/cue"

cc $COMMON "$ROOT/tools/test_iter18_substeps.c" "$ROOT/uze_billiards.c" -o "$OUT/substeps"
"$OUT/substeps"

cc $COMMON "$ROOT/tools/test_iter48_settling.c" "$ROOT/uze_billiards.c" -o "$OUT/settling"
"$OUT/settling"

cc $COMMON -ffunction-sections -fdata-sections "$ROOT/tools/test_iter49_sqrt.c" \
  -Wl,--gc-sections -o "$OUT/sqrt"
"$OUT/sqrt"

cc $COMMON -ffunction-sections -fdata-sections "$ROOT/tools/test_iter49_orientation.c" \
  -Wl,--gc-sections -o "$OUT/orientation"
"$OUT/orientation"

SMOOTH_COMMON="$(printf '%s' "$COMMON" | sed 's/-DRAM_TILES_COUNT=16/-DRAM_TILES_COUNT=32/') -DPOOL_RAM_TILE_BUDGET=32 -DPOOL_SMALL_BALL_ASSETS=1"
cc $SMOOTH_COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter49_render.c" "$ROOT/mode13_ball_assets.c" \
  "$ROOT/mode13_palette.c" "$ROOT/pool_math_tables.c" \
  -Wl,--gc-sections -o "$OUT/smooth_renderer"
"$OUT/smooth_renderer"

RENDER_COMMON="$COMMON -DPOOL_RAM_TILE_BUDGET=1 -DPOOL_AIM_TILE_RESERVE=0"
cc $RENDER_COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter45_renderer.c" "$ROOT/mode13_renderer.c" \
  "$ROOT/mode13_ball_assets.c" "$ROOT/mode13_palette.c" "$ROOT/pool_math_tables.c" \
  -Wl,--gc-sections -o "$OUT/renderer_lifecycle"
"$OUT/renderer_lifecycle"

FULL_RACK_COMMON="$COMMON -DPOOL_RAM_TILE_BUDGET=16 -DPOOL_AIM_TILE_RESERVE=0"
cc $FULL_RACK_COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter46_one_tile_rack.c" "$ROOT/mode13_renderer.c" \
  "$ROOT/mode13_ball_assets.c" "$ROOT/mode13_palette.c" "$ROOT/pool_math_tables.c" \
  -Wl,--gc-sections -o "$OUT/one_tile_rack"
"$OUT/one_tile_rack"

HIRES_RENDER_COMMON="$(printf '%s' "$COMMON" | sed 's/-DPOOL_LOW_FLICKER_BALLS=1/-DPOOL_LOW_FLICKER_BALLS=0/') -DPOOL_RAM_TILE_BUDGET=4 -DPOOL_AIM_TILE_RESERVE=0"
cc $HIRES_RENDER_COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter45_renderer.c" "$ROOT/mode13_renderer.c" \
  "$ROOT/mode13_ball_assets.c" "$ROOT/mode13_palette.c" "$ROOT/pool_math_tables.c" \
  -Wl,--gc-sections -o "$OUT/renderer_hires"
"$OUT/renderer_hires"

PROFILE_COMMON="$COMMON -DPOOL_HOST_PHYSICS_PROFILE=1"
cc $PROFILE_COMMON "$ROOT/tools/test_iter45_physics_profile.c" "$ROOT/uze_billiards.c" \
  -o "$OUT/physics_profile"
"$OUT/physics_profile"

cc $COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter18_push.c" "$ROOT/pool_math_tables.c" "$ROOT/uze_billiards.c" \
  -Wl,--gc-sections -o "$OUT/push"
"$OUT/push"

cc $COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter24_called_pocket.c" "$ROOT/pool_math_tables.c" "$ROOT/uze_billiards.c" \
  -Wl,--gc-sections -o "$OUT/called_pocket"
"$OUT/called_pocket"

cc $COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter27_shell.c" "$ROOT/pool_math_tables.c" "$ROOT/pool_ball_frames.c" "$ROOT/uze_billiards.c" \
  -Wl,--gc-sections -o "$OUT/game_shell"
"$OUT/game_shell"

cc $COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter52_aim.c" "$ROOT/pool_math_tables.c" "$ROOT/pool_ball_frames.c" "$ROOT/uze_billiards.c" \
  -Wl,--gc-sections -o "$OUT/aim"
"$OUT/aim"

cc $COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter41_cue.c" "$ROOT/pool_math_tables.c" "$ROOT/pool_ball_frames.c" "$ROOT/uze_billiards.c" \
  -Wl,--gc-sections -o "$OUT/cue_visual"
"$OUT/cue_visual"

cc $COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter43_match.c" "$ROOT/pool_math_tables.c" "$ROOT/pool_ball_frames.c" "$ROOT/uze_billiards.c" \
  -Wl,--gc-sections -o "$OUT/match"
"$OUT/match"

cc $COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter28_break_options.c" "$ROOT/pool_math_tables.c" "$ROOT/pool_ball_frames.c" "$ROOT/uze_billiards.c" \
  -Wl,--gc-sections -o "$OUT/break_options"
"$OUT/break_options"

CPU_FULL_COMMON="$(printf '%s' "$COMMON" | sed 's/-DPOOL_CPU_PLAYER=0/-DPOOL_CPU_PLAYER=1/') -DPOOL_CPU_BANK_SHOTS=1 -DPOOL_CPU_COMBO_SHOTS=1"
cc $CPU_FULL_COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter36_cpu.c" "$ROOT/pool_math_tables.c" "$ROOT/pool_ball_frames.c" "$ROOT/uze_billiards.c" \
  -Wl,--gc-sections -o "$OUT/cpu_full"
"$OUT/cpu_full"

CPU_BANK_COMMON="$(printf '%s' "$CPU_FULL_COMMON" | sed 's/-DPOOL_CPU_COMBO_SHOTS=1/-DPOOL_CPU_COMBO_SHOTS=0/')"
cc $CPU_BANK_COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter36_cpu.c" "$ROOT/pool_math_tables.c" "$ROOT/pool_ball_frames.c" "$ROOT/uze_billiards.c" \
  -Wl,--gc-sections -o "$OUT/cpu_bank"
"$OUT/cpu_bank"

CPU_COMBO_COMMON="$(printf '%s' "$CPU_FULL_COMMON" | sed 's/-DPOOL_CPU_BANK_SHOTS=1/-DPOOL_CPU_BANK_SHOTS=0/')"
cc $CPU_COMBO_COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter36_cpu.c" "$ROOT/pool_math_tables.c" "$ROOT/pool_ball_frames.c" "$ROOT/uze_billiards.c" \
  -Wl,--gc-sections -o "$OUT/cpu_combo"
"$OUT/cpu_combo"

CPU_BASIC_COMMON="$(printf '%s' "$CPU_COMBO_COMMON" | sed 's/-DPOOL_CPU_COMBO_SHOTS=1/-DPOOL_CPU_COMBO_SHOTS=0/')"
cc $CPU_BASIC_COMMON -ffunction-sections -fdata-sections \
  "$ROOT/tools/test_iter36_cpu.c" "$ROOT/pool_math_tables.c" "$ROOT/pool_ball_frames.c" "$ROOT/uze_billiards.c" \
  -Wl,--gc-sections -o "$OUT/cpu_basic"
"$OUT/cpu_basic"


AUDIO_COMMON="-std=gnu99 -O2 -Wall -Wextra -I$STUB -I$ROOT -DVIDEO_MODE=13 -DPOOL_FAST_VISUALS=1 -DPHYSICS_MAX_SUBSTEPS=8 -DSCROLLING=0 -DVRAM_TILES_H=24 -DSCREEN_TILES_H=24 -DSCREEN_TILES_V=17 -DVRAM_TILES_V=17 -DMAX_SPRITES=24 -DRAM_TILES_COUNT=16 -DPOOL_COMPACT_MODE13=1 -DPOOL_ROM_ONLY_BALL_RENDERER=1 -DPOOL_USE_INTERNAL_STRIPE_ATLAS=0 -DPOOL_BALL_AZ_FRAMES=8 -DPOOL_BALL_TILT_FRAMES=4 -DPOOL_NO_AUDIO=0 -DPOOL_HOST_AUDIO_TEST=1"
cc $AUDIO_COMMON "$ROOT/tools/test_iter33_audio.c" "$ROOT/pool_audio.c" -o "$OUT/audio"
"$OUT/audio"

for src in "$ROOT"/*.c; do
  case "$src" in
    */mode13_video_fixed.c) continue ;;
  esac
  cc $COMMON -Werror -fsyntax-only "$src"
done

CUELESS_COMMON="$COMMON -DPOOL_DRAW_CUE_STICK=0"
for src in "$ROOT"/*.c; do
  case "$src" in
    */mode13_video_fixed.c) continue ;;
  esac
  cc $CUELESS_COMMON -Werror -fsyntax-only "$src"
done

for src in "$ROOT"/*.c; do
  case "$src" in
    */mode13_video_fixed.c) continue ;;
  esac
  cc $CPU_FULL_COMMON -Werror -fsyntax-only "$src"
  cc $CPU_BANK_COMMON -Werror -fsyntax-only "$src"
  cc $CPU_COMBO_COMMON -Werror -fsyntax-only "$src"
  cc $CPU_BASIC_COMMON -Werror -fsyntax-only "$src"
done

cc $AUDIO_COMMON -Werror -fsyntax-only "$ROOT/pool_audio.c"

python3 "$ROOT/tools/verify_mode13_background_packing.py"
python3 "$ROOT/tools/gen_low_flicker_ball_tiles.py" --check
python3 "$ROOT/tools/verify_ball_art.py"
python3 "$ROOT/tools/test_ball_identity.py"
python3 "$ROOT/tools/gen_static_rack_tiles.py" --check
python3 "$ROOT/tools/verify_pocket_art.py"
python3 "$ROOT/tools/gen_cue_stick_tiles.py" --check
python3 "$ROOT/tools/verify_mode13_page_anchor.py"
python3 "$ROOT/tools/verify_pool_waves.py"

echo "iteration46 one-RAM-tile live balls, fidelity fallback, persistent sprites, faster break physics, extended packing, gameplay, CPU, audio, and art validation: PASS"
