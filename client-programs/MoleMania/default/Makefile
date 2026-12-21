# SPI graphics is the normal build; BACKEND=flash selects the old prototype.
BACKEND ?= spi
ifeq ($(BACKEND),flash)
include Makefile.flash
else
PYTHON ?= python3
.PHONY: all test test-emulator test-quest-interactions test-room12 test-room13 test-room14 test-room15 test-tutorial-signs test-network assets size
all:
	$(PYTHON) ../tools/build_spi.py
assets:
	$(PYTHON) ../tools/build_spi_assets.py
test: all
	$(PYTHON) ../tools/test_room_transitions.py
	$(PYTHON) ../tools/build_spi_assets.py --check
	$(PYTHON) ../tools/pack_room_solids.py --check
	$(PYTHON) ../tools/test_vs_audio.py
	$(PYTHON) ../tools/test_vs.py
	$(PYTHON) ../tools/test_bonus.py
	$(PYTHON) ../tools/test_spi_backend.py
	$(PYTHON) ../tools/compare_sprite_cache.py
	$(PYTHON) ../tools/test_spi_instructions.py
test-emulator: all
	$(PYTHON) ../tools/test_spi_emulator.py
test-quest-interactions: all
	$(PYTHON) ../tools/test_spi_emulator.py --quest-interactions-only
test-room12: all
	$(PYTHON) ../tools/test_spi_emulator.py --room12-only
test-room13: all
	$(PYTHON) ../tools/test_spi_emulator.py --room13-only
test-room14: all
	$(PYTHON) ../tools/test_spi_emulator.py --room14-only
test-room15: all
	$(PYTHON) ../tools/test_spi_emulator.py --room15-only
test-tutorial-signs: all
	$(PYTHON) ../tools/test_spi_emulator.py --tutorial-signs-only
test-network: all
	$(PYTHON) ../tools/test_vs_network.py
	$(PYTHON) ../tools/test_vs_network_avr.py
size:
	$(PYTHON) -c "from pathlib import Path; print(Path('spi/memory.json').read_text())"
endif
