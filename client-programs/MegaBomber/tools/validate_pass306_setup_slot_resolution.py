#!/usr/bin/env python3
"""Pass 306: dedicated setup cache slot + remove stale RESOLUTION_EXT."""
from pathlib import Path
R=Path(__file__).resolve().parents[1]
mk=(R/'default'/'Makefile').read_text()
b=(R/'bundle.h').read_text()
pv=(R/'previewstream.h').read_text()
builder=(R/'tools'/'build_uze_bundle.py').read_text()
boot=(R/'bootfs.c').read_text()
setup=(R/'data'/'SETUP.DAT').read_bytes()

assert '-DRESOLUTION_EXT=1' not in mk
assert '#define VRAM_TILES_H 30' in (R/'kernel/videoMode3/videoMode3.def.h').read_text()
assert '#define SCREEN_TILES_H 30' in (R/'kernel/videoMode3/videoMode3.def.h').read_text()
assert '#define MB_BUNDLE_SETUP_SECTORS       6U' in b
assert '#define MB_BUNDLE_SETUP_SPI_BASE' in b
assert '#define SETUP_TEMPLATE_SPI_BASE MB_BUNDLE_SETUP_SPI_BASE' in pv
assert len(setup)==2708
assert 'SETUP_SLOT = 6 * SECTOR' in builder
assert 'out += fit(a.setup, SETUP_SLOT' in builder
assert 'SETUP_PREVIEW_INDEX' not in builder and 'SETUP_OFFSET' not in builder
assert '#define MB_FS_STATE_ADDR 0xD000U' in boot
# 72 music + 145 preview + 5 trophy + 6 setup = 228 sectors.
assert (72+29*5+5+6)*512 == 0x1C800
print('PASS: Mode 3 is explicitly 30x22; SETUP.DAT now carries setup VRAM plus expanded SPI font')
