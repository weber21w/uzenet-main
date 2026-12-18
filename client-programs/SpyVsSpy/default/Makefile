# Active target: original GBC cartridge using the Mode14 engine reference.
.DEFAULT_GOAL := all
PYTHON ?= python3
.PHONY: all assets gbc gbc-assets reference gbc-reference verify test gbc-verify nes raster-test gbc-raster-test scene compositor compositor-test logic-assets logic-test collision-assets collision-test rooms-assets rooms-test live-assets live live-test
all assets gbc gbc-assets:
	$(MAKE) -f Makefile.gbc PYTHON="$(PYTHON)"
reference gbc-reference:
	$(MAKE) -f Makefile.gbc reference PYTHON="$(PYTHON)"
verify test gbc-verify: all
raster-test gbc-raster-test:
	$(MAKE) -f Makefile.gbc raster-test PYTHON="$(PYTHON)"
scene compositor compositor-test logic-assets logic-test collision-assets collision-test rooms-assets rooms-test live-assets live live-test:
	$(MAKE) -f Makefile.gbc $@ PYTHON="$(PYTHON)"
nes:
	$(MAKE) -f Makefile.nes PYTHON="$(PYTHON)"
SpyVsSpy.uze:
	$(error Full GBC gameplay is not implemented yet; make live builds the native input/locomotion slice. Archived NES UZE: data/legacy-nes/SpyVsSpy.uze)
