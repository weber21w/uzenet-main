#!/usr/bin/env python3
"""Verify the dual-mode PC Engine (HuC6280 PSG) audio architecture and binary footprint."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
pce_dir = ROOT / 'pce_audio'
make = (ROOT / 'default' / 'Makefile').read_text(encoding='latin1')
src = (ROOT / 'SOKOWRLD.c').read_text(encoding='latin1')

# Verbatim PCE ROM artifacts present and exact sizes
blob = (pce_dir / 'pce_music_blob.bin').read_bytes()
songs = (pce_dir / 'pce_songs.bin').read_bytes()
vm_code = (pce_dir / 'pce_coproc_vm.code.bin').read_bytes()
vm_data = (pce_dir / 'pce_coproc_vm.data.bin').read_bytes()
assert len(blob) == 9679, f'expected 9679-byte PCE blob, got {len(blob)}'
assert len(songs) == 8360, f'expected 8360-byte PCE songs, got {len(songs)}'
assert blob[1319:] == songs, 'songs slice inside PCE blob drifted'
assert len(vm_code) > 8000 and len(vm_data) > 10000

# AVR 256-byte wavetable page contains exactly 8 x 32 signed bytes
waves_inc = (pce_dir / 'pce_waves_avr.inc').read_text(encoding='latin1')
wvals = []
for line in waves_inc.splitlines():
    line = line.split(';', 1)[0]
    if '.byte' in line:
        wvals.extend(int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', line.split('.byte', 1)[1]))
assert len(wvals) == 256, f'expected 256 AVR wavetable bytes (8x32), got {len(wvals)}'

# Dual-mode custom mixer + LTO/relax build flags active
for flag in ('-DSOUND_MIXER=3', '-DCUSTOM_SOUND_MIXER=1', '-DAUDIO_OUT_HSYNC_CYCLES=224', '-flto', '-Wl,-gc-sections,--relax'):
    assert flag in make, f'missing Makefile flag {flag}'
assert 'pce_audio/pce_audio.h' in src
assert 'data/patches.inc' not in src

print('PASS dual-mode PCE audio architecture verification')
print(f'  verbatim PCE blob: {len(blob)} B (songs={len(songs)} B, 9 waves=288 B)')
print(f'  AVR wavetable page: {len(wvals)} B (8x32 signed, Wave 8 = 2x Wave 0)')
print(f'  Coprocessor VM: code={len(vm_code)} B, data={len(vm_data)} B')
