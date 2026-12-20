#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
c=(r/'rcproam_spivram_mode.c').read_text()
a=(r/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
app=(r/'RcProAm.c').read_text()
checks={
 'two-car control retained':'#define TEST_CAR_COUNT 2u' in app,
 'guard retained':'m18_loading_raster=1u;' in app and 'm18_loading_raster=0u;' in app,
 'assembly helper declared':'extern void M18Blit4bppRun' in c,
 'assembly helper used':c.count('M18Blit4bppRun(dst,src_row,s->palette,src_x,n);')==2,
 'helper exported':'.global M18Blit4bppRun' in a and 'M18Blit4bppRun:' in a,
 'packed source flash load':'lpm  r19,Z' in a,
 'horizontal reverse':'sbrs r25,7' in a and 'dec  r24' in a,
}
for k,v in checks.items():
 print(('PASS' if v else 'FAIL')+': '+k)
if not all(checks.values()): raise SystemExit(1)
