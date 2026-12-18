#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD=${TMPDIR:-/tmp}/blockattack_host_tests
CC=${CC:-cc}
CFLAGS="-std=c99 -Wall -Wextra -Werror -DBA_STOCK_MODE3=1 -DBA_MODE3_CURSOR_SPRITES=1 -I$ROOT/stub -I$ROOT -I$ROOT/data"

rm -rf "$BUILD"
mkdir -p "$BUILD"

for src in ba_input_device.c ba_game.c ba_particles.c ba_render.c ba_video.c ba_menu.c ba_sound.c ba_uzenet.c ba_netplay.c main.c stub/stub.c data/blockattack_tiles.c; do
	obj=$(printf "%s" "$src" | tr "/" "_" | sed "s/\.c$/.o/")
	$CC $CFLAGS -c "$ROOT/$src" -o "$BUILD/$obj"
done

# The normal frontend must not retain UzeNet symbols or require ba_uzenet.o.
if nm -u "$BUILD/main.o" | grep -q BA_UzeNet; then
	echo "disabled frontend still references UzeNet" >&2
	exit 1
fi
$CC $CFLAGS -DBA_ENABLE_UZENET=1 -c "$ROOT/main.c" -o "$BUILD/main_uzenet.o"
nm -u "$BUILD/main_uzenet.o" | grep -q BA_UzeNetInit
nm -u "$BUILD/main_uzenet.o" | grep -q BA_UzeNetPoll
$CC $CFLAGS -DBA_ENABLE_UZENET=1 -DBA_ENABLE_NETPLAY=1 \
	-DBA_NETPLAY_ROLE=1 -DBA_NETPLAY_INPUT_DELAY=3 \
	-c "$ROOT/main.c" -o "$BUILD/main_netplay.o"
nm -u "$BUILD/main_netplay.o" | grep -q BA_NetplayInit
nm -u "$BUILD/main_netplay.o" | grep -q BA_NetplayTakeFrame

$CC $CFLAGS "$ROOT/tests/test_mouse_input_device.c" "$ROOT/ba_input_device.c" \
	"$ROOT/stub/stub.c" -o "$BUILD/test_mouse_input_device"
"$BUILD/test_mouse_input_device"
$CC $CFLAGS -DBA_ENABLE_MOUSE=0 -c "$ROOT/ba_input_device.c" \
	-o "$BUILD/ba_input_device_nomouse.o"

for test in test_uzenet_protocol test_ta_rules test_bottom_vertical_match test_combo_display test_idle_chain_allocation test_chain_cascade test_compact_state test_packed_cells test_fast_lookup_tables test_ai_packed_cells test_iterative_garbage test_gray_garbage_support test_incoming_row_generation test_gray_incoming_injection test_monotonic_stop_cap test_gameplay_ai_verification test_garbage_staging_span test_deferred_garbage_delivery test_stop_saturation test_speed_progression test_ta_panel_source test_garbage_landing_shake test_garbage_resume_after_support_clear test_manual_raise_edges test_swap_hover_timing test_chain_swap_break test_native_60hz_timing test_native_active_panel_physics test_ta_generator_fidelity test_ta_frame_ordering test_ta_attack_queue_edges test_match_scan_cadence test_ai_scheduler_budget test_ai_display_frame_budget test_offline_heavy_frame_scheduler test_ai_worst_case_budget test_ai_fast_action_budget test_ai_decision_latency test_ai_stall_recovery test_ai_quality_planning test_scheduler_stagger test_swap_local_validation test_match_pop_sequence test_match_gravity_hold test_garbage_reveal_sequence; do
	$CC $CFLAGS "$ROOT/tests/$test.c" -o "$BUILD/$test"
	"$BUILD/$test"
done

for test in test_countdown_ai_idle; do
	$CC $CFLAGS "$ROOT/tests/$test.c" "$ROOT/ba_game.c" -o "$BUILD/$test"
	"$BUILD/$test"
done

for test in test_partial_garbage_pop test_long_simulation test_cursor_vertical_bounds test_ai_progress_stress test_gameplay_randomized test_p2_frozen_update test_buffered_action_primitives; do
	$CC $CFLAGS "$ROOT/tests/$test.c" "$ROOT/ba_game.c" -o "$BUILD/$test"
	"$BUILD/$test"
done

$CC $CFLAGS "$ROOT/tests/test_netplay_lockstep.c" "$ROOT/ba_netplay.c" \
	"$ROOT/ba_uzenet.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-o "$BUILD/test_netplay_lockstep"
"$BUILD/test_netplay_lockstep"

$CC $CFLAGS "$ROOT/tests/test_netplay_handshake.c" "$ROOT/ba_netplay.c" \
	"$ROOT/ba_uzenet.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-o "$BUILD/test_netplay_handshake"
"$BUILD/test_netplay_handshake"

$CC $CFLAGS -DF_CPU=28636360UL -DBA_ENABLE_UZENET=1 -DUART=1 \
	-DUART_RX_BUFFER_SIZE=128 -DUART_TX_BUFFER_SIZE=64 \
	"$ROOT/tests/test_uzenet_enabled_transport.c" -o "$BUILD/test_uzenet_enabled_transport"
"$BUILD/test_uzenet_enabled_transport"

$CC $CFLAGS "$ROOT/tests/test_smooth_rise_endpoint.c" \
	"$ROOT/ba_video.c" "$ROOT/ba_render.c" "$ROOT/ba_particles.c" \
	"$ROOT/ba_game.c" "$ROOT/stub/stub.c" -o "$BUILD/test_smooth_rise_endpoint"
"$BUILD/test_smooth_rise_endpoint"

$CC $CFLAGS -ffunction-sections -fdata-sections \
	"$ROOT/tests/test_bottom_pop_particles.c" "$ROOT/ba_render.c" \
	-Wl,--gc-sections -o "$BUILD/test_bottom_pop_particles"
"$BUILD/test_bottom_pop_particles"

$CC $CFLAGS "$ROOT/tests/test_particle_random_velocity.c" -o "$BUILD/test_particle_random_velocity"
"$BUILD/test_particle_random_velocity"

$CC $CFLAGS "$ROOT/tests/test_particle_atomic_redraw.c" -o "$BUILD/test_particle_atomic_redraw"
"$BUILD/test_particle_atomic_redraw"

$CC $CFLAGS -ffunction-sections -fdata-sections \
	"$ROOT/tests/test_render_cursor_garbage.c" "$ROOT/ba_render.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-Wl,--gc-sections -o "$BUILD/test_render_cursor_garbage"
"$BUILD/test_render_cursor_garbage"

$CC $CFLAGS -ffunction-sections -fdata-sections \
	"$ROOT/tests/test_mode3_cursor_sprites.c" "$ROOT/ba_render.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-Wl,--gc-sections -o "$BUILD/test_mode3_cursor_sprites"
"$BUILD/test_mode3_cursor_sprites"

SPLIT_CFLAGS="-std=c99 -Wall -Wextra -Werror -DBA_EXPERIMENTAL_SPLIT_SCROLL=1 -DBA_STOCK_MODE3=0 -DBA_MODE3_CURSOR_SPRITES=0 -I$ROOT/stub -I$ROOT -I$ROOT/data"
$CC $SPLIT_CFLAGS -ffunction-sections -fdata-sections \
	"$ROOT/tests/test_split_scroll_cursor.c" "$ROOT/ba_video.c" "$ROOT/ba_render.c" \
	"$ROOT/ba_particles.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-Wl,--gc-sections -o "$BUILD/test_split_scroll_cursor"
"$BUILD/test_split_scroll_cursor"

$CC $SPLIT_CFLAGS -ffunction-sections -fdata-sections \
	"$ROOT/tests/test_video_render_fastpath_equivalence.c" "$ROOT/ba_video.c" "$ROOT/ba_render.c" \
	"$ROOT/ba_particles.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-Wl,--gc-sections -o "$BUILD/test_video_render_fastpath_equivalence"
"$BUILD/test_video_render_fastpath_equivalence"

$CC $SPLIT_CFLAGS -ffunction-sections -fdata-sections \
	"$ROOT/tests/test_split_scroll_particle_keys.c" "$ROOT/ba_video.c" "$ROOT/ba_render.c" \
	"$ROOT/ba_particles.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-Wl,--gc-sections -o "$BUILD/test_split_scroll_particle_keys"
"$BUILD/test_split_scroll_particle_keys"

$CC $CFLAGS -ffunction-sections -fdata-sections \
	"$ROOT/tests/test_panel_idle_animation.c" "$ROOT/ba_video.c" "$ROOT/ba_render.c" \
	"$ROOT/ba_particles.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-Wl,--gc-sections -o "$BUILD/test_panel_idle_animation"
"$BUILD/test_panel_idle_animation"

$CC $CFLAGS -ffunction-sections -fdata-sections \
	"$ROOT/tests/test_start_overlay.c" "$ROOT/ba_video.c" "$ROOT/ba_render.c" \
	"$ROOT/ba_particles.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-Wl,--gc-sections -o "$BUILD/test_start_overlay"
"$BUILD/test_start_overlay"

$CC $CFLAGS -ffunction-sections -fdata-sections \
	"$ROOT/tests/test_round_result.c" "$ROOT/ba_video.c" "$ROOT/ba_render.c" \
	"$ROOT/ba_particles.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-Wl,--gc-sections -o "$BUILD/test_round_result"
"$BUILD/test_round_result"

$CC $CFLAGS "$ROOT/tests/test_title_menu.c" "$ROOT/ba_menu.c" \
	-o "$BUILD/test_title_menu"
"$BUILD/test_title_menu"

$CC $CFLAGS "$ROOT/tests/test_pause_menu.c" "$ROOT/ba_menu.c" \
	-o "$BUILD/test_pause_menu"
"$BUILD/test_pause_menu"

$CC $CFLAGS -DBA_ENABLE_SOUND=1 \
	"$ROOT/tests/test_sound_events.c" "$ROOT/ba_sound.c" "$ROOT/stub/stub.c" \
	-o "$BUILD/test_sound_events"
"$BUILD/test_sound_events"

$CC $CFLAGS -DBA_ENABLE_SOUND=1 \
	"$ROOT/tests/test_chain_sound_integration.c" "$ROOT/ba_game.c" "$ROOT/ba_sound.c" "$ROOT/stub/stub.c" \
	-o "$BUILD/test_chain_sound_integration"
"$BUILD/test_chain_sound_integration"

$CC $CFLAGS -DBA_ENABLE_SOUND=1 -DBA_ENABLE_MUSIC=1 \
	"$ROOT/tests/test_music_sequencer.c" "$ROOT/ba_sound.c" "$ROOT/stub/stub.c" \
	-o "$BUILD/test_music_sequencer"
"$BUILD/test_music_sequencer"

$CC $CFLAGS -ffunction-sections -fdata-sections \
    "$ROOT/tests/test_background_one_time.c" "$ROOT/ba_video.c" "$ROOT/ba_render.c" \
    "$ROOT/ba_particles.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
    -Wl,--gc-sections -o "$BUILD/test_background_one_time"
"$BUILD/test_background_one_time"

$CC $CFLAGS -ffunction-sections -fdata-sections \
	"$ROOT/tests/test_pause_video.c" "$ROOT/ba_video.c" "$ROOT/ba_render.c" \
	"$ROOT/ba_particles.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-Wl,--gc-sections -o "$BUILD/test_pause_video"

"$CC" $CFLAGS -ffunction-sections -fdata-sections -I"$ROOT/stub" \
	"$ROOT/tests/test_garbage_counter_video.c" "$ROOT/ba_video.c" "$ROOT/ba_render.c" \
	"$ROOT/stub/stub.c" -Wl,--gc-sections -o "$BUILD/test_garbage_counter_video"
"$BUILD/test_garbage_counter_video"

$CC $CFLAGS -ffunction-sections -fdata-sections \
	"$ROOT/tests/test_garbage_counter_idle_wake.c" "$ROOT/ba_video.c" "$ROOT/ba_render.c" \
	"$ROOT/stub/stub.c" -Wl,--gc-sections -o "$BUILD/test_garbage_counter_idle_wake"
"$BUILD/test_garbage_counter_idle_wake"
"$BUILD/test_pause_video"

$CC $CFLAGS -ffunction-sections -fdata-sections \
	"$ROOT/tests/test_title_screen.c" "$ROOT/ba_video.c" "$ROOT/ba_render.c" \
	"$ROOT/ba_particles.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-Wl,--gc-sections -o "$BUILD/test_title_screen"
"$BUILD/test_title_screen"

$CC $CFLAGS -ffunction-sections -fdata-sections \
	"$ROOT/tests/test_vs_presentation.c" "$ROOT/ba_video.c" "$ROOT/ba_render.c" \
	"$ROOT/ba_particles.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-Wl,--gc-sections -o "$BUILD/test_vs_presentation"
"$BUILD/test_vs_presentation"

$CC $CFLAGS -UBA_STOCK_MODE3 -DBA_STOCK_MODE3=0 -DBA_EXPERIMENTAL_SPLIT_SCROLL=1 \
	-ffunction-sections -fdata-sections \
	"$ROOT/tests/test_garbage_shake_visual.c" "$ROOT/ba_video.c" "$ROOT/ba_render.c" \
	"$ROOT/ba_particles.c" "$ROOT/ba_game.c" "$ROOT/stub/stub.c" \
	-Wl,--gc-sections -o "$BUILD/test_garbage_shake_visual"
"$BUILD/test_garbage_shake_visual"

python3 "$ROOT/tests/test_native_frame_timing_contract.py"
python3 "$ROOT/tests/test_video_mode_contract.py"
python3 "$ROOT/tests/test_video_mode_branch_range.py"
python3 "$ROOT/tests/test_video_mode_scanline_timing.py"
python3 "$ROOT/tests/test_split_scroll_raster_cycles.py"
python3 "$ROOT/tests/test_split_scroll_source_mapping.py"
python3 "$ROOT/tests/test_split_scroll_repeat_frame_state.py"
python3 "$ROOT/tests/test_split_scroll_cursor_tiles.py"
python3 "$ROOT/tests/test_uzenet_build_contract.py"
python3 "$ROOT/tests/test_netplay_build_contract.py"
python3 "$ROOT/tests/test_no_recursive_garbage.py"
python3 "$ROOT/tests/test_no_packed_ai_direct_compare.py"
python3 "$ROOT/tests/test_training_build_contract.py"
python3 "$ROOT/tests/test_mode3_cursor_tiles.py"
python3 "$ROOT/tests/test_garbage_metatile_tiles.py"
python3 "$ROOT/tests/test_panel_animation_tiles.py"
python3 "$ROOT/tests/test_input_buffer_contract.py"
python3 "$ROOT/tests/test_ta_cursor_repeat_contract.py"
python3 "$ROOT/tests/test_sound_build_contract.py"
python3 "$ROOT/tests/test_uzevbp_mouse_contract.py"

python3 "$ROOT/tests/test_ntsc_safe_layout.py"
python3 "$ROOT/tests/test_amoebax_background_assets.py"
python3 "$ROOT/tests/test_title_transition_input_latch.py"
python3 "$ROOT/tests/test_custom_video_mode_namespace.py"
python3 "$ROOT/tests/test_incoming_row_dark_tiles.py"
printf '%s\n' 'All Block Attack host tests passed.'
