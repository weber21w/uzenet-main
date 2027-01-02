.PHONY: all network check check-network check-robot-air check-run check-height-model clean
PYTHON ?= python3

all:
	$(PYTHON) tools/build.py

check-robot-air:
	$(PYTHON) -u tools/check_port.py --feature robot_air_all

check-run:
	$(PYTHON) -u tools/check_port.py --native-only --native-case run
	$(PYTHON) -u tools/check_port.py --feature port_controls_idle

check-height-model:
	$(PYTHON) -u tools/check_height_selection_avr.py

# Separate Uzenet ROM (UMK3NET.UZE); reuses build/actors' exported assets.
network:
	$(PYTHON) tools/build.py --network

# Two consoles through the real ESP endpoint; needs SFA2's NET_PROBE CUzeBox.
check-network:
	$(PYTHON) tools/build.py --network
	$(PYTHON) -u tools/check_network_game.py

check-legacy: check-source
	$(PYTHON) tools/check_coordinate_avr.py
	$(PYTHON) tools/check_ground_cache_avr.py
	$(PYTHON) tools/check_flying_distance_avr.py
	$(PYTHON) tools/check_button_clock_avr.py
	$(PYTHON) tools/check_psx_audio.py
	$(PYTHON) -u tools/check_loading.py --run-dir build/loading-check --report build/actors/loading-checks.json
	$(PYTHON) -u tools/check_port.py --palette-only
	$(PYTHON) -u tools/check_port.py --clock-only
	$(PYTHON) -u tools/check_port.py --rounds-only
	$(PYTHON) -u tools/check_port.py --rounds-only --round-case finish
	$(PYTHON) -u tools/check_port.py --frontend-only
	$(PYTHON) -u tools/check_port.py --world-only
	$(PYTHON) -u tools/check_port.py --casts-only
	$(PYTHON) -u tools/check_port.py --casts-only --cast-case prezaps
	$(PYTHON) -u tools/check_port.py --casts-only --cast-case flight
	$(PYTHON) -u tools/check_port.py --casts-only --cast-case low
	$(PYTHON) -u tools/check_port.py --air-combos-only
	$(PYTHON) -u tools/check_port.py --landing-only
	$(PYTHON) -u tools/check_port.py --punches-only
	$(PYTHON) -u tools/check_port.py --feature shake
	$(PYTHON) -u tools/check_port.py --feature combo_message
	$(PYTHON) -u tools/check_port.py --feature impacts
	$(PYTHON) -u tools/check_port.py --feature sektor
	$(PYTHON) -u tools/check_port.py --feature cyrax
	$(PYTHON) -u tools/check_port.py --feature stryker
	$(PYTHON) -u tools/check_port.py --feature zoom
	$(PYTHON) -u tools/check_port.py --feature smoke
	$(PYTHON) -u tools/check_port.py --feature bike_interrupts
	$(PYTHON) -u tools/check_port.py --feature held_throw
	$(PYTHON) -u tools/check_port.py --native-only --native-case paired-fractions
	$(PYTHON) -u tools/check_port.py --feature cpu_defence
	$(PYTHON) -u tools/check_port.py --native-only --native-case rules
	$(PYTHON) -u tools/check_port.py --native-only --native-case idle
	$(PYTHON) -u tools/check_port.py --native-only --native-case ground
	$(PYTHON) -u tools/check_port.py --native-only --native-case controls
	$(PYTHON) -u tools/check_port.py --native-only --native-case damage
	$(PYTHON) -u tools/check_port.py --native-only --native-case reaction
	$(PYTHON) -u tools/check_port.py --native-only --native-case dispatch
	$(PYTHON) -u tools/check_port.py --native-only --native-case protection
	$(PYTHON) -u tools/check_port.py --native-only --native-case run
	$(PYTHON) -u tools/check_port.py --native-only --native-case motion
	$(PYTHON) -u tools/check_port.py --native-only --native-case velocity
	$(PYTHON) -u tools/check_port.py --native-only --native-case ken
	$(PYTHON) -u tools/check_port.py --native-only --native-case kano-rules
	$(PYTHON) -u tools/check_port.py --native-only --native-case priority
	$(PYTHON) -u tools/check_port.py --native-only --native-case liu-bike
	$(PYTHON) -u tools/check_port.py --native-only --native-case liu-bike-edges
	$(PYTHON) -u tools/check_port.py --native-only --native-case air-cast
	$(PYTHON) -u tools/check_port.py --native-only --native-case air-cast-edges
	$(PYTHON) -u tools/check_port.py --native-only --native-case air-cast-pixels
	$(PYTHON) -u tools/check_port.py --native-only --native-case button-clock
	$(PYTHON) -u tools/check_port.py --native-only --native-case third-age
	$(PYTHON) -u tools/check_port.py --native-only --native-case bike
	$(PYTHON) -u tools/check_port.py --native-only --native-case bike-edges
	$(PYTHON) -u tools/check_port.py --native-only --native-case leg
	$(PYTHON) -u tools/check_port.py --native-only --native-case collapse
	$(PYTHON) -u tools/check_port.py --native-only --native-case nocol-casts
	$(PYTHON) -u tools/check_port.py --native-only --native-case leg-edges
	$(PYTHON) -u tools/check_port.py --native-only --native-case combo-airborne
	$(PYTHON) -u tools/check_port.py --native-only --native-case combo-flight
	$(PYTHON) -u tools/check_port.py --native-only --native-case height
	$(PYTHON) -u tools/check_port.py --native-only --native-case height-ground
	$(PYTHON) -u tools/check_port.py --native-only --native-case cap-ground
	$(PYTHON) -u tools/check_port.py --native-only --native-case cap-eligibility
	$(PYTHON) -u tools/check_port.py --native-only --native-case uppercut-wait
	$(PYTHON) -u tools/check_port.py --native-only --native-case normal-return
	$(PYTHON) -u tools/check_port.py --native-only --native-case terminal-dispatch
	$(PYTHON) -u tools/check_port.py --native-only --native-case return-guard
	$(PYTHON) -u tools/check_port.py --native-only --native-case swipe
	$(PYTHON) -u tools/check_port.py --native-only --native-case swipe-pixels
	$(PYTHON) -u tools/check_port.py --native-only --native-case swipe-interrupts
	$(PYTHON) -u tools/check_port.py --native-only --native-case block-exit
	$(PYTHON) -u tools/check_port.py --native-only --native-case air-slam
	$(PYTHON) -u tools/check_port.py --native-only --native-case air-slam-edges
	$(PYTHON) -u tools/check_port.py --native-only --native-case clone
	$(PYTHON) -u tools/check_port.py --native-only --native-case clone-edges
	$(PYTHON) -u tools/check_port.py --native-only --native-case clone-view
	$(PYTHON) -u tools/check_port.py --native-only --native-case sky-ice
	$(PYTHON) -u tools/check_port.py --native-only --native-case sky-ice-edges
	$(PYTHON) -u tools/check_port.py --native-only --native-case sky-ice-pixels
	$(PYTHON) -u tools/check_port.py --native-only --native-case sky-ice-worlds
	$(PYTHON) -u tools/check_port.py --native-only --native-case projectile-clipping
	$(PYTHON) -u tools/check_port.py --native-only --native-case presentation
	$(PYTHON) -u tools/check_port.py --native-only --native-case cast-reentry
	$(PYTHON) -u tools/check_port.py --native-only --native-case render
	$(PYTHON) -u tools/check_port.py --native-only --native-case getup
	$(PYTHON) -u tools/check_port.py --input-timing-only
	$(PYTHON) -u tools/check_port.py --native-world-only
	$(PYTHON) -u tools/check_port.py --corner-juggle-only
	$(PYTHON) -u tools/check_port.py --combos-only
	$(PYTHON) -u tools/check_port.py --throws-only
	$(PYTHON) -u tools/check_port.py

clean:
	rm -f build/net/*.o build/net/MK.elf build/net/MK.hex build/net/MK.bin
	rm -f build/actors/*.o build/actors/MK.elf build/actors/MK.hex build/actors/MK.bin

.PHONY: check-source check-native-models check-storage-compatibility check-release-gameplay check-release-checkpoint
BUILD_DIR ?= build/actors
CLEAN_DIR ?= build/clean-release

check-source:
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) -m unittest discover -s tools -p 'test_*.py'

check-native-models:
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_psx_audio.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_psx_audio.py --sfx 78 85 --report $(BUILD_DIR)/audio-run-stream-checks.json
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_audio_priority_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_run_samples_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_jump_samples_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_psx_audio.py --sfx 93 94 --sfx-bytes 65536 --report $(BUILD_DIR)/flip-samples-avr-checks.json
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_quick_samples_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_wasted_samples_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_wasted_voice_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_jump_poses_avr.py --candidate $(BUILD_DIR)
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_shot_phases_avr.py --candidate $(BUILD_DIR)
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_row_blit_avr.py --candidate $(BUILD_DIR)
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_bank63_write_avr.py --candidate $(BUILD_DIR)
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_draw_height_avr.py --candidate $(BUILD_DIR)
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_hud_rows_avr.py --candidate $(BUILD_DIR)
	$(PYTHON) tools/check_loading_irq_avr.py --artifacts $(BUILD_DIR) --report $(BUILD_DIR)/loading-irq-avr-checks.json
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_blood_origin_avr.py --candidate $(BUILD_DIR)
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_damage_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_protection_reactions_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_coordinate_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_height_selection_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_ground_cache_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_ground_all_avr.py --candidate $(BUILD_DIR)
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_flying_distance_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_button_clock_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_cooldowns_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_bomb_paths_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_copied_y_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_cpu_combos_avr.py --candidate $(BUILD_DIR)
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_cpu_plan_avr.py --candidate $(BUILD_DIR)
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_hsync_mixer.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_audio_resampling.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_psx_audio.py --all-sync --sfx-bytes 65536 --report $(BUILD_DIR)/all-sync-stream-checks.json

# Optional migration evidence; requires the historical reference ROMs named
# by these scripts, rather than just a fresh export of the current sources.
check-storage-compatibility:
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_runtime_rules_avr.py
	UMK3_CHECK_ASSETS=$(BUILD_DIR) $(PYTHON) tools/check_storage_migrations.py

check-release-gameplay:
	$(PYTHON) -u tools/check_release_matrix.py --candidate $(BUILD_DIR)
	$(PYTHON) -u tools/check_loading.py --artifacts $(BUILD_DIR) --run-dir build/release-loading --report $(BUILD_DIR)/loading-checks.json
	$(PYTHON) -u tools/check_loading.py --artifacts $(BUILD_DIR) --sd-preset SLOW --retry-fault --run-dir build/release-loading-slow --report $(BUILD_DIR)/loading-slow-checks.json

check-release-checkpoint:
	$(PYTHON) tools/check_release_checkpoint.py --candidate $(BUILD_DIR) --clean $(CLEAN_DIR)

# Required checks for the current eight-fighter ROM. Historical diagnostic
# modes remain available above; some require retired layouts/debug settings.
.PHONY: check check-legacy
check: check-source check-native-models check-release-gameplay
