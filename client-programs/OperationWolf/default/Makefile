.PHONY: all assets check emulator check-network check-performance check-release
all:
	python3 ../tools/build.py
assets:
	python3 ../tools/build.py --assets
check: all
	python3 ../tools/check_input.py
	python3 ../tools/check_assembly_input.py
	python3 ../tools/check_assembly_clear.py
	python3 ../tools/check_game.py
	python3 ../tools/check_game_30.py
	python3 ../tools/check_campaign.py
	python3 ../tools/check_game_avr.py
	python3 ../tools/check_assembly_coop.py
	python3 ../tools/check_campaign_avr.py
	python3 ../tools/check_campaign_sprites.py
	python3 ../tools/check.py
	python3 ../tools/check_hybrid_video.py
	python3 ../tools/check_raster.py
	python3 ../tools/check_cursor.py
	python3 ../tools/check_sprites.py
	python3 ../tools/check_audio.py
	python3 ../tools/check_audio_timing.py
	python3 ../tools/check_audio_synthesis.py
	python3 ../tools/check_audio_combat.py
	python3 ../tools/check_death_debug.py
emulator:
	python3 ../tools/build_emulator.py
check-network: all
	python3 ../tools/check_network.py
check-release: all
	python3 ../tools/check_release.py
check-performance: all
	python3 ../tools/check_performance.py
	python3 ../tools/check_campaign_performance.py
	python3 ../tools/check_endurance.py
	python3 ../tools/check_mouse_performance.py
	python3 ../tools/check_frame_intervals.py --fields 1200
