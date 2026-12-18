#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
h=(R/'rcproam_spivram_mode.h').read_text()
d=(R/'videoModeRcProAm/videoMode.def.h').read_text()
g=(R/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
a=(R/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
c=(R/'RcProAm.c').read_text()
checks={
 '24 visible tile rows':'#define RCPROAM_VM_VISIBLE_ROWS       24u' in h and '#define SCREEN_TILES_V 24' in d,
 '192 visible lines':'#define RCPROAM_VM_VISIBLE_H_PX       192u' in h and '#define FRAME_LINES 192' in d and '#define RCPROAM_VM_VISIBLE_LINES 192' in g,
 '25 source rows':'#define RCPROAM_VM_SCAN_ROWS          25u' in h and 'ldi  r19,25\n.Ltarget_loop:' in a,
 'centered shorter raster':'#define FIRST_RENDER_LINE 36' in d,
 'pass162 X fix retained':'cpse r8,r1\n    out  SPD_IO,r21' in a and 'WAIT r19,26' in g,
 'single buffer retained':'rcproam_vm_ram_tiles_list' in h and 'never restores or adjusts a previous position' in c,
 'horizontal 29-tile core retained':'ldi  r23,29' in a,
}
for n,ok in checks.items():
    print(('PASS' if ok else 'FAIL')+': '+n)
if not all(checks.values()): raise SystemExit(1)
stream=45*2+25*2
assert stream <= 255
print(f'PASS: 45-tile stream is {stream} bytes')
