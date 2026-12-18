#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
a=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
l=(root/'audio/m18_audio_loader.c').read_text()
start=a.index('.Lrcp_idle:')
end=a.index('/* --------------------------------------------------------------------- */', start)
idle=a[start:end]
for token in ('SYNC_FLAG_VSYNC','SYNC_FLAG_FIELD','sts  sync_flags,ZL'):
    assert token in idle, f'idle path must publish {token}'
assert 'WaitVsync(36);' in l, 'CUzeBox ACMD41 recovery still needs frame wait'
for token in ('M18_LOAD_DIAG_FAT','M18_LOAD_DIAG_SPI','M18_LOAD_DIAG_OPEN','M18_LOAD_DIAG_COPY_A','M18_LOAD_DIAG_VERIFY'):
    assert token in l, f'missing loader diagnostic {token}'
print('PASS pass178: ready=0 publishes VSync; loader progress is visible')
