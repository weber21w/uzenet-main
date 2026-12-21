# Build firmware; regenerate missing asset banks from explicit resources.
PROJECT_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
PYTHON ?= python3
export AVR_BIN PACKROM

.PHONY: all assets intro128 clean help
all:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/build_default.py"

# Re-export from the ROM-validated resources, mono FLAC music and WAV SFX.
assets:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/build_assets.py"

intro128:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/build_intro128.py"

# Keep exported assets, recovered source data, emulator settings and saves.
clean:
	$(RM) "$(PROJECT_ROOT)/default/SFA2.uze" "$(PROJECT_ROOT)/default/build.json"

help:
	@echo "make: rebuild firmware and pack SFA2.uze with WALK.DAT"
	@echo "make assets: regenerate assets (Python NumPy/Pillow, ffmpeg, host gcc)"
	@echo "Optional overrides: PYTHON, AVR_BIN (directory), PACKROM (executable)"
	@echo "make clean: remove only the default ROM and local build record"
