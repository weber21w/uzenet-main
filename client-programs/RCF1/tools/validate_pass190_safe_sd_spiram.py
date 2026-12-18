#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
boot=(R/'loader/bootfs.c').read_text()
hdr=(R/'loader/bootfs.h').read_text()
main=(R/'loader/loader_main.c').read_text()

# Never jump into fixed Bootloader API addresses if the 5.0.06+ contract is absent.
sig='loader_signature_ok=MBFS_HasLoader();'
assert sig in boot
p=boot.index(sig)
q=boot.index('u8 ferr=BootFsFatInit(&fs);',p)
assert 'if(!loader_signature_ok)' in boot[p:q]

# Recovery baseline is conservative: no fast FAT reads in the active loader.
step=boot[boot.index('u8 BootFsLoadStep(void)'):boot.index('u16 BootFsLoadDone(void)')]
assert 'MBFS_Read_Sector_Fast' not in step
assert 'MBFS_Next_Sector_Fast' not in step
assert 'u8 budget=RCP_SAFE_STEP;' in step
assert '#define RCP_SAFE_STEP         16U' in boot

# First sector proves SD source before SPI transfer, then proves SPI readback.
assert 'AudioBufferHeadOk()' in step
assert 'RCP_BOOTFS_DIAG_SOURCE' in step
assert 'SpiRamWriteFrom' in step
assert 'AudioSpiHeadOk()' in step
assert 'RCP_BOOTFS_DIAG_SPICOPY' in step
assert step.index('AudioBufferHeadOk()') < step.index('SpiRamWriteFrom') < step.index('AudioSpiHeadOk()')
assert '#define RCP_BOOTFS_DIAG_SOURCE        6u' in hdr
assert '#define RCP_BOOTFS_DIAG_SPICOPY       7u' in hdr

# Parent still does full-raster FAT/SPI init before shortening the loading screen.
init=main.index('if(!BootFsInit())')
banks=main.index('if(BootFsSpiRamBanks()<64U)',init)
short=main.index('SetRenderingParameters(LOADER_FIRST_RENDER_LINE,LOADER_RENDER_LINES);',banks)
assert init < banks < short
print('PASS190: strict Bootloader gate + SD-safe reads + first-sector SD/SPI proof')
