.DEFAULT_GOAL := all
BARB_NET ?= 1
BARB_SID ?= 1
BARB_PUBLIC ?= 0
.PHONY: all clean check-logic check-spi-logic check-ending check-blood check-blades check-enemy-colors check-network check-audio check-frontend check-pause check-motion media
all:
	BARB_NET=$(BARB_NET) BARB_SID=$(BARB_SID) BARB_PUBLIC=$(BARB_PUBLIC) python3 ../tools/build_sfa.py
clean:
	python3 ../tools/clean_generated.py
check-logic:
	$(MAKE) -f ../resources/legacy-mode748.mk check-logic
check-spi-logic:
	python3 ../tests/check_logic.py --spi
	python3 ../tests/check_startup_defaults.py
check-ending:
	python3 ../tests/check_ending.py
	python3 ../tests/check_ending_assets.py
	python3 ../tests/check_head_football.py
	python3 ../tests/check_head_flight.py
check-blood:
	python3 ../tests/check_blood.py
check-blades:
	python3 ../tests/check_blades.py
	python3 ../tests/check_scaling.py
check-enemy-colors:
	python3 ../tests/check_enemy_colors.py
check-network:
	python3 ../tests/check_network.py
check-frontend:
	python3 ../tests/check_frontend.py
check-pause:
	python3 ../tests/check_pause_asm.py
	python3 ../tests/check_pause_snapshot.py
	python3 ../tests/check_pause_assets.py
check-motion:
	python3 ../tests/check_walk_motion.py
check-audio:
	python3 ../tests/check_audio.py
	python3 ../tests/check_sfa_audio.py
	python3 ../tests/check_sfa_mixer.py
media:
	bash ../resources/make-makefile.sh
	$(MAKE) -f ../resources/legacy-mode748.mk media

.PHONY: editions
editions:
	BARB_NET=$(BARB_NET) BARB_SID=$(BARB_SID) python3 ../tools/build_editions.py
