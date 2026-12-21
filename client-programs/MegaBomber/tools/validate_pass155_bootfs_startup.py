#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text(); h=(R/'bootfs.h').read_text(); g=(R/'gui.h').read_text()
assert 'spiram=2' in (R/'gameinfo.properties').read_text()
assert 'spiram=2' in (R/'gameinfo_midi.properties').read_text()
assert 'spiram=64' in (R/'gameinfo_adpcm4.properties').read_text()
assert 'PORTD |= (1<<PD6)' in b and 'DDRD  |= (1<<PD6)' in b
assert 'BootFsFatInit' in b and 'err=MBFS_Init(fs);' in b
assert 'MB_BOOTFS_DIAG_FS_ERR_BASE' in h
assert 'SD CMD0 FAILED' in g and 'NO FAT FILESYSTEM' in g
assert 'MB_BOOTFS_DIAG_NO_LOADER' in b
print('pass155 bootfs startup checks: PASS')
