#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile.intro').read_text()
h=(root/'kernel/uzebox.h').read_text()
assert '-DEXTERNAL_MUSIC=1' in mk, 'ADPCM intro must select u16 external-music StartSong API'
assert 'extern void StartSong(u16 songOffset);' in h
assert 'extern void StartSong(const char *midiSong);' in h
print('PASS: ADPCM BASE selects EXTERNAL_MUSIC u16 StartSong API')
