#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
asm=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
c=(root/'RcProAm.c').read_text()
checks={
    'row address extern': '.extern rcproam_vm_row_addr' in asm,
    'row bank extern': '.extern rcproam_vm_row_bank' in asm,
    'camera address load': (('ldi  XL,lo8(rcproam_vm_row_addr)' in asm and 'ld   r26,X+' in asm and 'ld   r27,X' in asm) or ('lds  r26,rcproam_vm_test_camera_base' in asm and 'lds  r27,rcproam_vm_test_camera_base+1' in asm)),
    'camera bank load': ('ldi  XL,lo8(rcproam_vm_row_bank)' in asm and 'ld   r15,X' in asm) or ('clr  r15' in asm),
    'camera bank sent to SPI': 'out  RCP_SPDR_IO,r15' in asm,
    'timing transfer 20 to 8': 'WAIT r19,8\n\n    rcall .Lrcp_render_spi_flash_240' in asm,
    'joypad input': 'pad=ReadJoypad(0);' in c,
    'camera update': ('RcProAmVmSetCamera(camera_x,camera_y);' in c) or ('publish_test_coarse_camera(camera_x,camera_y);' in c),
    '8px horizontal': 'nx-8u' in c and 'nx+8u' in c,
    '8px vertical': 'ny-8u' in c and 'ny+8u' in c,
    'start reset': 'pad&BTN_START' in c,
}
failed=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS' if v else 'FAIL'), k)
if failed: raise SystemExit(1)
print(f'pass142 coarse-scroll validation: {len(checks)} checks passed')
