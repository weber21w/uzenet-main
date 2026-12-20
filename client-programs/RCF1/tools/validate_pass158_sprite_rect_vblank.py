#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
c=(R/'RcProAm.c').read_text()
m=(R/'rcproam_spivram_mode.c').read_text()
v=(R/'videoModeRcProAm/videoMode.c').read_text()
a=(R/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
 'deterministic sprite rectangle':'last_col' in c and 'last_row' in c and 'rcproam_vm_ram_tile_cell[ri]' in c,
 'no per-pixel ram tile search':'RcProAmVmFindRamTile(col,row)' not in c,
 'sorted stream fast path':'void RcProAmVmBuildRamTileStreamSorted' in m,
 'fast commit':'void RcProAmVmCommitPreparedHeadsFast' in v and 'RcProAmVmCommitPreparedHeadsFast();' in c,
 'coarse camera cache':'camera_heads_valid' in c and 'tx!=camera_tile_x_cache' in c,
 'renderer timing untouched':('WAIT r19,27' in a or 'WAIT r19,26' in a) and 'call rcproam_vm_render_scanline_hot' in a,
}
for k,ok in checks.items():
 print(('PASS' if ok else 'FAIL'),k)
 if not ok: raise SystemExit(1)
print('PASS pass158 sprite rectangle/VBlank checks')
