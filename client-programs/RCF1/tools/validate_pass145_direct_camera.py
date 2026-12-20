#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
main=(root/'RcProAm.c').read_text()
asm=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
scalar=('rcproam_vm_test_camera_base' in main and 'rcproam_vm_test_camera_base' in asm)
row=('rcproam_vm_row_addr[r]=(uint16_t)a;' in main and '.extern rcproam_vm_row_addr' in asm)
checks={
 'camera publisher exists':'publish_test_coarse_camera' in main,
 'camera publication path current': row or scalar,
 'atomic publication':'cli();' in main and 'SREG=sreg;' in main,
 'movement invokes publisher':'publish_test_coarse_camera(camera_x,camera_y);' in main,
 'renderer consumes current camera publication': row or scalar,
}
bad=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS' if v else 'FAIL'),k)
raise SystemExit(1 if bad else 0)
