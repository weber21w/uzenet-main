#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
mk=(R/'default'/'Makefile').read_text()
b=(R/'bundle.h').read_text()
boot=(R/'bootfs.c').read_text()
bh=(R/'bootfs.h').read_text()
script=(R/'tools'/'build_uze_bundle.py').read_text()
assert 'KEEP_MAP_UZES ?= 0' in mk
assert "rm -f $(MIDI_MAP_UZES)" in mk
assert "rm -f $(ADPCM_MAP_UZES)" in mk
assert "rm -f $(ADPCM4_MAP_UZES)" in mk
assert 'KEEP_MAP_UZES=1' in mk
assert '#define MB_BUNDLE_ROM_PAYLOAD_BYTES  61440UL' in b
assert '#define MB_BUNDLE_ROM_HEADER_BYTES     512U' in b
assert '#define MB_BUNDLE_ROM_SECTORS        121U' in b
assert 'sector=(u16)target_map*MB_BUNDLE_ROM_SECTORS;' in boot
assert 'N * 61,952 bytes' in bh
assert 'ROM_BYTES = 512 + 61440' in script and 'ROM_SECTORS = ROM_BYTES // SECTOR' in script
assert 121*512 == 512+61440 == 61952
assert 22*61952 == 1362944
print('PASS: MegaBomber map record = 512-byte UZE header + 60 KiB padded program = 61,952 bytes / 121 sectors')
print('PASS: map N is directly bootable at outer-UZE sector 121*N')
print('PASS: release targets prune temporary map UZEs; KEEP_MAP_UZES=1 preserves them for development')
