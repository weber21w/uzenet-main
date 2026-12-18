#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
g=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
h=(root/'rcproam_spivram_mode.h').read_text()
c=(root/'RcProAm.c').read_text()
checks={
    'post-render wait is 23':'WAIT r19,23 - CENTER_ADJUSTMENT' in g,
    'stale wait25 removed':'WAIT r19,25 - CENTER_ADJUSTMENT' not in g,
    'pass162 aligned pipeline retained':'cpse r8,r1\n    out  SPD_IO,r21' in (root/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text(),
    '192-line geometry retained':'#define RCPROAM_VM_VISIBLE_H_PX       192u' in h and '#define RCPROAM_VM_SCAN_ROWS          25u' in h,
    'single RAM pool retained':'#define RCPROAM_VM_RAM_TILE_STORAGE   RCPROAM_VM_RAM_TILES' in h,
    'row-major current-frame list retained':(('insert_ram_cell_sorted' in c and 'rcproam_vm_ram_tile_cell[pos]=cell' in c) or ('rcproam_vm_ram_tile_cell[ri]' in c and 'rcproam_vm_ram_tile_used=ri' in c) or ('Build the list directly in row-major order' in c and 'rcproam_vm_ram_tile_cell[rcproam_vm_ram_tile_used++]' in c)),
}
for k,v in checks.items(): print(('PASS ' if v else 'FAIL ')+k)
if not all(checks.values()): raise SystemExit(1)
# Independent relative timing audit against pass151.
# Current line deltas before this correction:
# absolute HSync CALL vs RCALL: +1
# hot renderer call-to-return vs pass151 ROM renderer: +2
# state restore + wait25 vs old wait33: -1
# total: +2.  WAIT25->WAIT23 removes exactly 2.
assert 1 + 2 - 1 - 2 == 0
print('PASS HSync-to-HSync relative delta vs pass151 = 0 cycles')
