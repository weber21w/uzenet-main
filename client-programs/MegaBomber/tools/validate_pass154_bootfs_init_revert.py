#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
a=(R/'kernel/bootlib_min.s').read_text()
b=(R/'bootfs.c').read_text()
h=(R/'bootfs.h').read_text()
g=(R/'gui.h').read_text()
assert 'MBFS_Init:\n    call BL_FAT_Init\n    jmp MB_SPI_Set_Max' in a
assert 'MBFS_Init:\n    call MB_SPI_Set_SD' not in a
assert 'MB_BOOTFS_DIAG_NO_LOADER' in h
assert 'MB_DIAG_SET(MB_BOOTFS_DIAG_NO_LOADER)' in b
assert 'BOOTLOADER MISSING' in g and 'SD/FAT INIT FAILED' in g
print('pass154 bootfs-init revert: PASS')
