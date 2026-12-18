#!/usr/bin/env python3
from pathlib import Path
p=Path(__file__).resolve().parents[1]/'videoModeRcProAm'/'videoModeRcProAmSpiVramKernelGlue.s'
s=p.read_text()
checks={
 'visible limit initialized': 'ldi  r23,RCPROAM_VM_VISIBLE_LINES' in s,
 'row reload initialized': 'ldi  r21,2' in s and 'mov  r22,r21' in s,
 'no renderer r22=64': 'ldi  r22,64' not in s,
 'tile multiply uses r18': 'mul  r17,r18' in s,
 'tile0 multiply uses r18': 'mul  r16,r18' in s,
 'inner counter uses r19': 'ldi  r19,30' in s and 'dec  r19' in s,
 'no inner counter r23': 'ldi  r23,30' not in s and 'dec  r23' not in s,
 'frame compare preserved': 'cp   r20,r23' in s,
 'timing replacement nop': "NOP replaces" in s and '    nop\n    mul  r16,r18' in s,
}
for k,v in checks.items(): print(('PASS' if v else 'FAIL'), k)
if not all(checks.values()): raise SystemExit(1)
print(f'{sum(checks.values())}/{len(checks)} checks passed')
