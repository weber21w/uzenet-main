#!/usr/bin/env python3
from pathlib import Path
import sys
root=Path(__file__).resolve().parents[1]
s=(root/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
g=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
    'aligned chain uses persistent zero r24':'cpse r18,r24\n    rjmp .La_ram_to_rom_p5' in s,
    'fine chain uses persistent zero r24':'cpse r18,r24\n    rjmp .Lf_ram_to_rom_p5' in s,
    'bad post-MUL zero test removed':'cpse r18,r1' not in s,
    'r24 cleared before raster':'clr  r24' in g[g.index('sub_video_mode_rcproam:'):g.index('.Lrcp_next_scan_line:')],
    'r24 re-cleared after each hot line':'clr  r24' in g[g.index('call rcproam_vm_render_scanline_hot'):g.index('#elif RCPROAM_SPI_TILE_DIAG')],
}
failed=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('OK   ' if v else 'FAIL ')+k)
if failed: sys.exit(1)
