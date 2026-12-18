#!/usr/bin/env python3
from pathlib import Path
import sys
root=Path(__file__).resolve().parents[1]
s=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
core=(root/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
checks=[
    ('128-cell map stride is used for row arithmetic','ldi  r18,128' in s),
    ('64-byte graphics tile constant is staged','ldi  r22,64' in s or 'ldi  r18,64' in s),
    ('streamed ROM tile renderer multiplies tile ID by 64','mul  r20,r22' in core or 'mul  r17,r18' in s),
    ('map stride and graphics tile size remain distinct','ldi  r18,128' in s and ('ldi  r22,64' in s or 'ldi  r18,64' in s)),
]
failed=False
for name,ok in checks:
    print(('PASS' if ok else 'FAIL')+': '+name)
    failed |= not ok
sys.exit(1 if failed else 0)
