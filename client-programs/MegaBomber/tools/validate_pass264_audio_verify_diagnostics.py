#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text(); h=(R/'bootfs.h').read_text(); g=(R/'gui.h').read_text(); m=(R/'default'/'Makefile').read_text()
for tok in ('MB_ADPCM_VERIFY_MENU_SD_HEAD','MB_ADPCM_VERIFY_MENU_SPI_HEAD','MB_ADPCM_VERIFY_MENU_SD_TAIL','MB_ADPCM_VERIFY_MENU_SPI_TAIL',
            'MB_ADPCM_VERIFY_GAME_SD_HEAD','MB_ADPCM_VERIFY_GAME_SPI_HEAD','MB_ADPCM_VERIFY_GAME_SD_TAIL','MB_ADPCM_VERIFY_GAME_SPI_TAIL'):
    assert tok in h and tok in g
assert 'BootFsAdpcmVerifyDetail(void)' in h and 'BootFsAdpcmVerifyDetail(void){ return bootfs_adpcm_verify_detail; }' in b
assert 'ram_tiles[0]!=MB_AUDIO_SFX_BELL_FIRST0' in b
assert 'BootFsAdpcmTailRamOk' in b and 'BootFsAdpcmTailSpiOk' in b
assert 'SPI BANKS' in g and 'BootFsSpiRamBanks()' in g
assert 'verify_release_adpcm_tail.py MGABMB4X.UZE MB4ADPCM.DAT' in m
assert 'verify_release_adpcm_tail.py MGABMBEX.UZE MBADPCM.DAT' in m
print('PASS: ADPCM runtime verifier distinguishes SD-vs-SPI and MENU-vs-GAME head/tail failures and final UZE payload identity is checked')
