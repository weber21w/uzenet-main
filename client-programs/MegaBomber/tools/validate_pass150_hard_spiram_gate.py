#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
eng=(R/'engine.h').read_text()
gui=(R/'gui.h').read_text()
bfh=(R/'bootfs.h').read_text()
bfc=(R/'bootfs.c').read_text()
assert 'u8 BootFsSpiRamBanks(void);' in bfh
assert 'u8 BootFsSpiRamBanks(void)' in bfc and 'return spi_banks;' in bfc
assert 'if(spi_capacity<32U) FatalSpiRamRequirement(spi_capacity);' in eng
assert eng.index('if(spi_capacity<32U) FatalSpiRamRequirement(spi_capacity);') < eng.index('MbAdpcmInit(resume_adpcm_cache,(u8)(resume==MB_RESUME_GAME));')
assert 'void FatalSpiRamRequirement(u8 detected_banks)' in gui
fn=gui.split('void FatalSpiRamRequirement(u8 detected_banks)',1)[1].split('void MainMenu()',1)[0]
assert 'SPI RAM INIT FAILED' in fn and 'NEED 2MB SPI RAM' in fn
assert 'RESET TO RETRY' in fn and 'for(;;) WaitVsync(1);' in fn
assert 'StartDown' not in fn and 'ADown' not in fn and 'guistate' not in fn and 'gamestate' not in fn
print('PASS: EX hard-stops before audio/menu/gameplay when SPI RAM is missing or <2 MiB')
