#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
main=(root/'RcProAm.c').read_text()
mk=(root/'default/Makefile').read_text()
asm=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks=[
 ('manual poll follows wait', 'WaitVsync(1);' in main and 'ReadControllers();' in main and 'pad=ReadJoypad(0);' in main),
 ('kernel vsync poll disabled', '-DCONTROLLERS_VSYNC_READ=0' in mk),
 ('camera publisher retained', ('RcProAmVmSetCamera(camera_x,camera_y);' in main) or ('publish_test_coarse_camera(camera_x,camera_y);' in main)),
 ('coarse 8px controls retained', 'nx-8u' in main and 'nx+8u' in main and 'ny-8u' in main and 'ny+8u' in main),
 ('live row table retained', 'rcproam_vm_row_addr' in asm and 'rcproam_vm_row_bank' in asm),
]
for name,ok in checks:
 print(('PASS ' if ok else 'FAIL ')+name)
 if not ok: raise SystemExit(1)
print(f'{len(checks)} checks passed')
