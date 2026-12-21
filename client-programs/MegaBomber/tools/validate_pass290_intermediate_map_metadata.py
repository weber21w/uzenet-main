#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
mk=(R/'default'/'Makefile').read_text()
mi=(R/'gameinfo_midi.properties').read_text()
a4=(R/'gameinfo_adpcm4.properties').read_text()
mi_map=(R/'gameinfo_midi_map.properties').read_text()
a4_map=(R/'gameinfo_adpcm4_map.properties').read_text()
assert 'gameinfo_adpcm4_map.properties' in mk and 'gameinfo_midi_map.properties' in mk
assert 'dependency=' not in mi_map
assert 'dependency=' not in a4_map
assert 'spiram=2' in mi_map
assert 'spiram=64' in a4_map
assert 'dependency=MGBMIDI.DAT' in mi
assert 'dependency=MGB4ADPC.DAT' in a4
assert 'packrom mbintro_patch.uze MGABMBER.UZE ../gameinfo_midi.properties' in mk
assert '--intro-parent --parent-uze MBINTRO.UZE' in mk
assert 'packrom mb4intro_patch.uze MGABMB4X.UZE ../gameinfo_adpcm4.properties' in mk
print('PASS: temporary map/base UZEs are dependency-free; both final editions use dedicated BASE parents')
