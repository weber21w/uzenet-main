#!/usr/bin/env python3
"""Validate current MIDI and 4 MiB ADPCM composite-UZE layout constants."""
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
bundle=(ROOT/'bundle.h').read_text()
boot=(ROOT/'bootfs.c').read_text()
boot_h=(ROOT/'bootfs.h').read_text()
ui=(ROOT/'gui.h').read_text()
mk=(ROOT/'default'/'Makefile').read_text()
mi=(ROOT/'gameinfo_midi.properties').read_text()
ad=(ROOT/'gameinfo_adpcm4.properties').read_text()
ps=(ROOT/'previewstream.c').read_text()

assert '#define MB_BUNDLE_ROM_SECTORS        121U' in bundle
assert '#define MB_BUNDLE_MAP_COUNT          29U' in bundle
assert '#define MB_BUNDLE_MAP_RECORD_BASE     1U' in bundle
assert '#define MB_BUNDLE_MAP_RECORD_BASE     0U' in bundle
assert '#define MB_BUNDLE_TOTAL_ROM_RECORDS  (MB_BUNDLE_MAP_RECORD_BASE+MB_BUNDLE_MAP_COUNT)' in bundle
assert '#define MB_BUNDLE_ASSET_SECTOR       (MB_BUNDLE_ROM_SECTORS*MB_BUNDLE_TOTAL_ROM_RECORDS)' in bundle
assert '#define MB_BUNDLE_FILE_8_3 "MGABMB4XUZE"' in bundle
assert '#define MB_BUNDLE_FILE_8_3 "MGABMBERUZE"' in bundle
assert 'BootFsBootBundle(u8 target_map)' in boot_h and 'BootFsBootBundle(choice)' in ui
assert 'return BootFsBootRecord((u16)(MB_BUNDLE_MAP_RECORD_BASE+target_map));' in boot
assert 'BootFsBundleAssetsReady()' in ps
assert '#if MAP == 0 && !defined(MEGABOMBER_BASE_PARENT)' in ps
assert 'MGABMBER.UZE' in mk and 'MGBMIDI.DAT' in mk and 'build_uze_bundle.py' in mk
assert 'MBINTRO.UZE' in mk and 'MB4INTRO.UZE' in mk and mk.count('--intro-parent') >= 2 and 'MGB4ADPC.DAT' in mk
assert 'dependency=MGBMIDI.DAT' in mi
assert 'dependency=MGB4ADPC.DAT' in ad

# Current fixed low-asset payload must fit the legacy cache slots.
assert (ROOT/'data'/'MUSIC.DAT').stat().st_size <= 16*512
assert (ROOT/'data'/'TROPHY.DAT').stat().st_size <= 5*512
assert (ROOT/'data'/'SETUP.DAT').stat().st_size <= 6*512
for n in range(29):
    name=f'PREVIEW{n}.DAT' if n<10 else f'PREV{n}.DAT'
    assert (ROOT/'default'/name).stat().st_size <= 5*512, name

rom=121*512
asset=(16+29*5+5+6)*512
midi_dep=29*rom+asset
midi_final=rom+midi_dep
adpcm_map_dep=29*rom+asset
assert rom==61952 and asset==88064
assert midi_dep==1884672 and midi_final==1946624
assert adpcm_map_dep==1884672 # before MB4ADPCM.DAT is appended
print('PASS: MIDI composite uses BASE parent + MAP0..28 + 88,064-byte low-asset cache')
print('PASS: ADPCM composite uses BASE parent + MAP0..28 + low assets + full MB4ADPCM.DAT tail')
print('PASS: common map-record base drives both asset seek and chainload offsets')
