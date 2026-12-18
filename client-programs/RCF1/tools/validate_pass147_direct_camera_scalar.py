#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
main=(root/'RcProAm.c').read_text()
hdr=(root/'rcproam_spivram_mode.h').read_text()
mode=(root/'rcproam_spivram_mode.c').read_text()
asm=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
 'scalar declared':'extern volatile uint16_t rcproam_vm_test_camera_base;' in hdr,
 'scalar defined':'volatile uint16_t rcproam_vm_test_camera_base;' in mode,
 'publisher writes scalar':'rcproam_vm_test_camera_base=base;' in main,
 'publisher formula':'tile_y*TEST_MAP_W+tile_x' in main,
 'atomic publication':'cli();' in main and 'SREG=sreg;' in main,
 'renderer extern':'.extern rcproam_vm_test_camera_base' in asm,
 'renderer loads scalar':'lds  r26,rcproam_vm_test_camera_base' in asm and 'lds  r27,rcproam_vm_test_camera_base+1' in asm,
 'renderer adds row':'mul  r17,r18' in asm and 'add  r26,r0' in asm and 'adc  r27,r1' in asm,
 'cycle pad':'.rept 6' in asm,
 'diagnostic map changes each column':'x+((uint8_t)(y<<1))' in main,
}
bad=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS' if v else 'FAIL'),k)
raise SystemExit(1 if bad else 0)
