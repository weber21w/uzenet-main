# Wolfenduino FX: ADPCM music + two effects lanes. Requires 4 MiB SPI RAM.
# Python 3 + NumPy; AVR_BIN may point to an AVR GCC bin directory.
# Windows example: make PYTHON="C:/path/to/python.exe"
.SUFFIXES:
PYTHON ?= python3
.PHONY: all assets test clean
all:
	"$(PYTHON)" ../Tools/build.py
assets:
	"$(PYTHON)" ../Tools/build.py --assets-only
test:
	"$(PYTHON)" ../Tools/test_audio.py
clean:
	"$(PYTHON)" -c "from pathlib import Path; [p.unlink() for p in Path('../build/adpcm').glob('*.o')]"
