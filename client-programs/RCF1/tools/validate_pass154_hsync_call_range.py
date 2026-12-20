#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
asm=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks=[
 ('visible HSync uses absolute CALL', '.Lrcp_next_scan_line:\n    call hsync_pulse' in asm),
 ('no relative HSync calls remain', 'rcall hsync_pulse' not in asm),
 ('visible renderer remains absolute CALL', 'call rcproam_vm_render_scanline_hot' in asm),
 ('frame-end NOP+RCALL collapsed exactly', '    nop\n    call hsync_pulse' not in asm),
 ('hot renderer has no relative CALL', 'rcall rcproam_vm_render_scanline_hot' not in asm),
]
for name,ok in checks:
    print(('PASS' if ok else 'FAIL')+': '+name)
if not all(ok for _,ok in checks): raise SystemExit(1)
print(f'PASS154/155: {len(checks)} checks passed')
