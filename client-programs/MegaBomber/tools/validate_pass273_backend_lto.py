#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'default/Makefile').read_text()
assert 'CFLAGS += -flto' in s
assert 'LDFLAGS += -flto' in s
assert 'ifeq ($(ADPCM),1)\nCFLAGS += -flto' not in s
assert 'ifeq ($(ADPCM),1)\nLDFLAGS += -flto' not in s
assert '$(filter-out -flto,$(CFLAGS)) -c  $<' in s  # ABI-sensitive exceptions retained
assert 'backend-size:' in s
assert 'backend-size-critical:' in s
assert 'compare_backend_size.py --map $(MAP)' in s
assert 'ADPCM=0 ADPCM4=0' in s
assert 'ADPCM=1 ADPCM4=0' in s
assert 'ADPCM=1 ADPCM4=1' in s
print('PASS: pass273 common LTO + MIDI/ADPCM2/ADPCM4 backend measurement targets')
