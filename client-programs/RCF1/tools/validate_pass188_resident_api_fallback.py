#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
boot=(R/'loader/bootfs.c').read_text()
hdr=(R/'loader/bootfs.h').read_text()
main=(R/'loader/loader_main.c').read_text()
mk=(R/'loader/Makefile').read_text()

# Strict signature is retained as a diagnostic, but is no longer a pre-FAT hard gate.
assert 'loader_signature_ok=MBFS_HasLoader();' in boot
assert 'if(!MBFS_HasLoader())' not in boot
sig=boot.index('loader_signature_ok=MBFS_HasLoader();')
fat=boot.index('u8 ferr=BootFsFatInit(&fs);',sig)
probe=boot.index('spi_banks=SpiRamInitGetSize();',fat)
assert sig < fat < probe
assert 'u8 BootFsLoaderSignatureOk(void){ return loader_signature_ok; }' in boot
assert 'uint8_t BootFsLoaderSignatureOk(void);' in hdr

# Cold FAT/SPI initialization still occurs before any short-raster transition.
init=main.index('if(!BootFsInit())')
banks=main.index('if(BootFsSpiRamBanks()<64U)',init)
short=main.index('SetRenderingParameters(LOADER_FIRST_RENDER_LINE,LOADER_RENDER_LINES);',banks)
assert init < banks < short

# Fatal display distinguishes an FS error from a signature-warning condition.
assert 'if(diag&RCP_BOOTFS_DIAG_FS_BASE) SetTile(0,1,TILE_COPY_A);' in main
assert 'if(!BootFsLoaderSignatureOk()) SetTile(0,2,TILE_COPY_B);' in main

# Match the real MegaBomber intro build's relevant parent/intro defines.
assert '-DMEGABOMBER_BASE_PARENT=1 -DMEGABOMBER_INTRO=1' in mk
assert '-DNO_EEPROM_FORMAT=1' not in mk
print('PASS188: resident FAT API is authoritative; strict Bootloader signature is diagnostic only')
print('PASS188: FAT and 64-bank SPI sizing remain full-raster; short raster begins afterward')
