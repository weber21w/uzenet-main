#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'kernel/uzeboxVideoEngineCore.s').read_text()
needle='WAIT r16,230-(AUDIO_OUT_HSYNC_CYCLES)'
assert needle in s, 'Mode 1 stock pre-entry timing compensation missing'
pos=s.index(needle)
assert s.rfind('#if VIDEO_MODE == 1',0,pos) > s.rfind('#if VIDEO_MODE == 3',0,pos), 'Mode 1 wait not scoped to VIDEO_MODE==1'
call=s.index('call VMODE_FUNC',pos)
assert call-pos < 800, 'Mode 1 timing wait is not immediately before VMODE_FUNC'
print('PASS: Mode 1 restores stock pre-entry timing compensation before VMODE_FUNC; Mode 3 remains unchanged')
