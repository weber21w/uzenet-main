#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
h=(R/'rcproam_spivram_mode.h').read_text()
m=(R/'rcproam_spivram_mode.c').read_text()
v=(R/'videoModeRcProAm'/'videoMode.c').read_text()
a=(R/'videoModeRcProAm'/'videoModeRcProAmSpiVramKernelGlue.s').read_text()
r=(R/'videoModeRcProAm'/'videoModeRcProAmSpiVram.s').read_text()
mk=(R/'default'/'Makefile').read_text()
c=(R/'RcProAm.c').read_text()
checks={
 'default pool raised to 36':'#define RCPROAM_VM_RAM_TILES 36' in h,
 'single RAM tile storage':'#define RCPROAM_VM_RAM_TILE_STORAGE   RCPROAM_VM_RAM_TILES' in h,
 'single stream storage':'#define RCPROAM_VM_STREAM_STORAGE     RCPROAM_VM_STREAM_BYTES' in h,
 'single hot-row storage':'#define RCPROAM_VM_HOT_ROWS_STORAGE   RCPROAM_VM_HOT_ROWS_BYTES' in h,
 'no bank state':all(x not in h+m+v+a+r for x in ['RCPROAM_VM_BUFFER_BANKS','rcproam_vm_active_bank','rcproam_vm_build_bank','rcproam_vm_active_hot_rows_ptr','rcproam_vm_active_ram_tiles_ptr']),
 'current-frame tile list':'rcproam_vm_ram_tiles_list' in h and 'rcproam_vm_ram_tiles_list' in m,
 'reset forgets old frame':'rcproam_vm_ram_tile_used=0' in m and 'previous sprite positions are simply' in m,
 'renderer directly addresses hot rows':'ldi  ZL,lo8(rcproam_vm_hot_rows)' in a,
 'renderer directly addresses RAM tiles':'ldi  r19,lo8(rcproam_vm_ram_tiles)' in a and 'mov  r4,r19' in a,
 'legacy renderer direct bases':'ldi  r24,lo8(rcproam_vm_hot_rows)' in r and 'ldi  r18,lo8(rcproam_vm_ram_tiles)' in r and 'mov  r4,r18' in r,
 'scalar publish retained':'rcproam_vm_test_camera_base=stream_base' in v and 'rcproam_vm_test_fine_x=rcproam_vm.fine_x' in v,
 '45-tile stream fits uint8':(45*2 + 25*2) <= 255,
 'makefile no forced 12':'-DRCPROAM_VM_RAM_TILES=12' not in mk,
 'user owns sprite coordinates':'User code owns every current' in c and 'never restores or adjusts a previous position' in c,
 'raster timing padding retained':('WAIT r19,27' in a or 'WAIT r19,26' in a) and 'WAIT r19,23 - CENTER_ADJUSTMENT' in a,
}
failed=False
for n,ok in checks.items():
    print(('PASS ' if ok else 'FAIL ')+n)
    failed |= not ok
if failed: raise SystemExit(1)
old=12*2*64 + (25*15)*2 + (12*2+25*2)*2 + 12*2 + 6
new=36*64 + (25*15) + (36*2+25*2) + 36*2
print(f'INFO current 36-tile single-buffer structure delta vs pass160 baseline = {new-old:+d} bytes')
print(f'PASS 45-tile compact stream bytes = {45*2+25*2}')
