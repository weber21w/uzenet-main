#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
a=(R/'audio/m18_audio_loader.c').read_text()
s=(R/'audio/m18_bootfs_min.s').read_text()
m=(R/'RcProAm.c').read_text()
checks={
 'no zero-raster audio copy':'M18BootFsFastRenderBegin()' not in a,
 '24-line loader':'M18_LOAD_RASTER_LINES          24u' in a,
 '128 sector fast bursts':'M18_LOAD_FAST_SECTORS_PER_STEP 128u' in a,
 '16 sector safe retry':'M18_LOAD_SAFE_SECTORS_PER_STEP 16u' in a,
 'field yield between bursts':'WaitVsync(1);' in a and 'in_step>=step' in a,
 'fast resident FAT wrappers':'M18FSReadSectorFast' in s and 'M18FSNextSectorFast' in s and 'call M18_SPI_Set_Max' in s,
 'retry conservative':'load_attempt(1u)' in a and 'load_attempt(0u)' in a,
 'cars still wrap angle8':'car_angle8[i]=(uint8_t)(car_angle8[i]+2u);' in m and 'car_angle8[i]>>2' in m,
}
bad=[k for k,v in checks.items() if not v]
if bad:
    raise SystemExit('FAIL: '+', '.join(bad))
print('PASS pass182 current-MegaBomber incremental loader + continuous angle8 rotation')
