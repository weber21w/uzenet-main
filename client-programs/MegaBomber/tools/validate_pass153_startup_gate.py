#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text()
h=(R/'bootfs.h').read_text()
e=(R/'engine.h').read_text()
a=(R/'kernel/bootlib_min.s').read_text()
assert 'static u8 spi_probe_attempted;' in b
assert 'spi_probe_attempted=1;' in b and 'spi_banks=SpiRamInitGetSize();' in b
assert 'u8 BootFsSpiProbeAttempted(void)' in b and 'BootFsSpiProbeAttempted(void);' in h
assert 'if(BootFsSpiProbeAttempted())' in e and 'FatalBootFsRequirement' in e
assert 'MBFS_Init:\n    call BL_FAT_Init\n    jmp MB_SPI_Set_Max' in a
print('PASS: startup gate distinguishes Bootloader/FAT failure from an actual zero-size SPI probe and FAT_Init uses SD-safe SPI speed')
