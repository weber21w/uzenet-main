#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
a=(R/'audio/m18_audio_loader.c').read_text()
h=(R/'audio/m18_audio_loader.h').read_text()
m=(R/'RcProAm.c').read_text()
asm=(R/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
 'full raster selected before loader':'m18_loading_lines=RCPROAM_VM_VISIBLE_H_PX;' in a and 'M18_LOAD_RASTER_LINES' not in a,
 'step contains no vsync wait':'WaitVsync(' not in a[a.index('uint8_t M18AudioLoadStep(void)'):a.index('uint8_t M18AudioLoadFromUze(void)')],
 'begin step api':'M18AudioLoadBegin(void)' in a and 'M18AudioLoadStep(void)' in a and 'M18_AUDIO_LOAD_BUSY' in h,
 'main pumps loader steps':'M18AudioLoadBegin();' in m and 'while(ae==M18_AUDIO_LOAD_BUSY)' in m and 'M18AudioLoadStep();' in m,
 '128 sector fast step':'M18_LOAD_FAST_SECTORS_PER_STEP 128u' in a,
 '16 sector safe step':'M18_LOAD_SAFE_SECTORS_PER_STEP 16u' in a,
 'fast retry restarts':'m18_load_fast=0u;' in a and 'return load_restart();' in a,
 'stage before getstate':'M18_LOAD_DIAG_GETSTATE' in a and a.index('RcProAmVmSetDiagnostic(M18_LOAD_DIAG_GETSTATE)') < a.index('M18BootFsGetState(&m18_load_fs)'),
 'stage before open':'a' and a.index('RcProAmVmSetDiagnostic(M18_LOAD_DIAG_OPEN)') < a.index('M18BootFsOpenSelf(&m18_load_fs)'),
 'stage before seek':a.index('RcProAmVmSetDiagnostic(M18_LOAD_DIAG_SEEK)') < a.index('M18BootFsSkipSectors(&m18_load_fs'),
 'loading assembly runtime count':'lds  r23,m18_loading_lines' in asm,
 'cars still continuous angle8':'car_angle8[i]=(uint8_t)(car_angle8[i]+2u);' in m and 'car_angle8[i]>>2' in m,
}
bad=[k for k,v in checks.items() if not v]
if bad:
    raise SystemExit('FAIL: '+', '.join(bad))
print('PASS pass183 bounded MegaBomber-style step loader; Step() itself contains no VSync wait')
