#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile').read_text()
boot=(root/'audio/m18_bootfs.c').read_text()
h=(root/'audio/m18_bootfs.h').read_text()
main=(root/'RcProAm.c').read_text()
loader=(root/'audio/m18_audio_loader.c').read_text()
checks={
    'single-UZE append packaging':'append_m18_audio.py --uze $(BASE_UZE)' in mk and 'RCPROAM.DAT' not in mk,
    'self loader objects linked':'m18_audio_loader.o m18_bootfs.o' in mk,
    'parent preload disabled':'-DRCPROAM_PARENT_PRELOAD=0' in mk,
    'no resident bootlib include':'bootlib_min' not in boot and 'm18_bootfs_min' not in h,
    'direct SD CMD17':'sd_command(17u,arg)' in boot,
    'SDHC CMD8/ACMD41/CMD58':'sd_command(8u,0x1aaUL)' in boot and 'sd_acmd41(0x40000000UL)' in boot and 'sd_command(58u,0u)' in boot,
    'FAT16 and FAT32':'fs->fat_type=(clusters<65525UL)?16u:32u' in boot,
    'root 8.3 self lookup':'"RCPROAM UZE"' in boot,
    'fragmented chain traversal':'fat_next(fs,fs->current_cluster)' in boot,
    'safe SD rate':'SPCR=_BV(SPE)|_BV(MSTR)|_BV(SPR0)' in boot and 'SPSR=_BV(SPI2X)' in boot,
    'SPI RAM max restored':'M18BootFsSpiRamEarlySetup();' in boot,
    'startup actually loads':'M18AudioLoadBegin()' in main,
    '121 sector seek':'M18_AUDIO_UZE_RECORD_SECTORS' in loader,
}
for k,v in checks.items():
    print(('PASS' if v else 'FAIL')+': '+k)
if not all(checks.values()): raise SystemExit(1)
print('PASS: Pass191 self-contained FAT preload contract')
