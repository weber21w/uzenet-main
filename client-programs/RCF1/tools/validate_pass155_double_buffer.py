#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
h=(root/'rcproam_spivram_mode.h').read_text()
m=(root/'rcproam_spivram_mode.c').read_text()
c=(root/'RcProAm.c').read_text()
v=(root/'videoModeRcProAm/videoMode.c').read_text()
a=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
r=(root/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
checks=[]
def ck(n,x): checks.append((n,bool(x)))
ck('two overlay banks', 'RCPROAM_VM_BUFFER_BANKS       2u' in h and 'RCPROAM_VM_RAM_TILES 12' in h)
ck('hot rows doubled', 'RCPROAM_VM_HOT_ROWS_STORAGE' in h and 'rcproam_vm_hot_rows[RCPROAM_VM_HOT_ROWS_STORAGE]' in m)
ck('streams doubled', 'RCPROAM_VM_STREAM_STORAGE' in h and 'rcproam_vm_row_stream[RCPROAM_VM_STREAM_STORAGE]' in m)
ck('inactive bank build', 'rcproam_vm_build_bank=(uint8_t)(rcproam_vm_active_bank^1u)' in m)
ck('active hot pointer', 'rcproam_vm_active_hot_rows_ptr' in h and 'lds  ZL,rcproam_vm_active_hot_rows_ptr' in a)
ck('active RAM pointer', 'rcproam_vm_active_ram_tiles_ptr' in h and 'lds  r4,rcproam_vm_active_ram_tiles_ptr' in a)
ck('atomic bank publish', 'cli();' in v and 'rcproam_vm_active_bank=bank' in v and 'SREG=sreg;' in v)
ck('camera scalars swap with buffers', 'rcproam_vm_test_camera_base=stream_base' in v and 'rcproam_vm_test_fine_x=rcproam_vm.fine_x' in v)
ck('no live edge cache', 'rcproam_vm_edge_pixels' not in h and 'rcproam_vm_edge_pixels' not in m and 'rcproam_vm_edge_pixels' not in a and 'rcproam_vm_edge_pixels' not in r)
ck('balanced direct edge loads', '.Lrcp_edge0_rom:' in a and '.Lrcp_edge1_rom:' in a and ('WAIT r19,27' in a or 'WAIT r19,26' in a))
ck('static map row-head path', 'prepare_track_row_heads' in c and ('RcProAmVmCommitPreparedHeads();' in c or 'RcProAmVmCommitPreparedHeadsFast();' in c))
ck('prepared commit avoids SPI reads', 'void RcProAmVmCommitPreparedHeads' in v and 'RcProAmVmRefreshRowHeads();' not in v[v.index('void RcProAmVmCommitPreparedHeads'):v.index('void SetTileTable')])
ck('finalizer targets inactive bank argument', 'RcProAmVmFinalizeHotTargets(hot)' in m and 'movw r30,r24' in r)
bad=[n for n,x in checks if not x]
for n,x in checks: print(('PASS' if x else 'FAIL')+': '+n)
if bad: raise SystemExit(1)
print(f'PASS155: {len(checks)} double-buffer checks passed')
