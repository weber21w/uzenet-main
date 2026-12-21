.PHONY: all network check check-network clean
PYTHON ?= python3

all:
	$(PYTHON) tools/build.py

# Separate Uzenet ROM (UMK3NET.UZE); reuses build/actors' exported assets.
network:
	$(PYTHON) tools/build.py --network

# Two consoles through the real ESP endpoint; needs SFA2's NET_PROBE CUzeBox.
check-network:
	$(PYTHON) tools/build.py --network
	$(PYTHON) -u tools/check_network_game.py

check:
	$(PYTHON) tools/test_psx_assets.py
	$(PYTHON) tools/test_sprite_bounds.py
	$(PYTHON) tools/test_psx_backgrounds.py
	$(PYTHON) tools/test_source_combat.py
	$(PYTHON) tools/test_source_geometry.py
	$(PYTHON) tools/test_source_actions.py
	$(PYTHON) tools/test_source_world.py
	$(PYTHON) tools/test_source_ground.py
	$(PYTHON) tools/test_source_movement.py
	$(PYTHON) tools/test_source_run.py
	$(PYTHON) tools/test_source_storage.py
	$(PYTHON) tools/test_source_stationary.py
	$(PYTHON) tools/test_source_sonya_bike.py
	$(PYTHON) tools/test_source_liu_bike.py
	$(PYTHON) tools/test_source_air_cast.py
	$(PYTHON) tools/test_source_sky_ice.py
	$(PYTHON) tools/test_source_clone.py
	$(PYTHON) tools/test_source_air_slam.py
	$(PYTHON) tools/test_command_programs.py
	$(PYTHON) tools/test_fixed_asm.py
	$(PYTHON) tools/test_source_legs.py
	$(PYTHON) tools/test_source_collapse.py
	$(PYTHON) tools/test_source_throws.py
	$(PYTHON) tools/test_source_corner_juggle.py
	$(PYTHON) tools/test_source_combos.py
	$(PYTHON) tools/test_source_punches.py
	$(PYTHON) tools/test_source_casts.py
	$(PYTHON) tools/test_source_projectiles.py
	$(PYTHON) tools/test_source_damage_freeze.py
	$(PYTHON) tools/test_psx_audio.py
	$(PYTHON) tools/test_psx_title_victory.py
	$(PYTHON) tools/test_psx_select.py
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
