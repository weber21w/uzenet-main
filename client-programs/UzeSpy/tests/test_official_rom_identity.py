#!/usr/bin/env python3
from pathlib import Path
import json,re
root=Path(__file__).resolve().parents[1]
meta=json.loads((root/'official-rom.json').read_text())
src=(root/'UzeSpy.c').read_text()
mk=(root/'default/Makefile').read_text()
assert meta['room_rom_id']=='UZESPY00'
assert meta['file_name']=='UZESPY.UZE'
assert isinstance(meta['build'],int) and meta['build']>=1
header=(root/'uzenet_rom_identity.h').read_text()
assert '#define UZENET_ROM_IDENTITY_MAGIC "UZROMID1"' in header
assert '#define UZESPY_ROOM_ROM_ID "UZESPY00"' in src
assert 'UZENET_ROM_IDENTITY_DEFINE(UZESPY_RELEASE_MARKER, UZESPY_ROOM_ROM_ID, UZESPY_BUILD)' in src
assert 'UZESPY_RELEASE_MARKER' in src and 'KeepReleaseMarker();' in src
assert 'UZESPY_BUILD := $(shell python3 ../tools/uzenet_rom_metadata.py ../official-rom.json --field build)' in mk
assert '-DUZESPY_BUILD=$(UZESPY_BUILD)UL' in mk
print('PASS: UzeSpy official Room ID/build metadata drives embedded UZROMID1 marker')
