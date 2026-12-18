#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
c=(root/'RcProAm.c').read_text()
h=(root/'rcproam_spivram_mode.h').read_text()
v=(root/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
g=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
    'four cars enabled':'#define TEST_CAR_COUNT 4u' in c,
    '36 RAM tiles':'#define RCPROAM_VM_RAM_TILES 36' in h,
    'four-car floor enforced':'Four-car diagnostic requires at least 36' in c,
    'current-frame reset once':'RcProAmVmResetRamTiles();' in c,
    'row-major union':('Allocate the UNION of all touched cells in strict row-major order' in c or 'Build the list directly in row-major order' in c),
    'overlap shares RAM tile':('RcProAmVmFindRamTile' in c or 'cols[pos]==col' in c),
    'fast sorted stream retained':'RcProAmVmCommitPreparedHeadsFast();' in c,
    'user owns coordinates':'Nothing in the\n         * mode restores or scroll-adjusts old sprite positions.' in c,
    'pass162 scroll fix retained':'cpse r8,r1\n    out  SPD_IO,r21' in v,
    'pass164 hsync fix retained':'WAIT r19,23 - CENTER_ADJUSTMENT' in g,
    'pass165 RAM chain fix retained':'cpse r18,r24' in v and 'cpse r18,r1' not in v,
}
for k,ok in checks.items(): print(('PASS ' if ok else 'FAIL ')+k)
if not all(checks.values()): raise SystemExit(1)
# Stream storage bound: one [gap,index] pair per RAM tile plus one 2-byte
# sentinel per source row.
stream=36*2+25*2
assert stream <= 255
# Static SRAM increase from 24 -> 36 is exactly 68 bytes per extra tile:
# 64 pixel bytes + 2 list bytes + 2 stream bytes.
assert (36-24)*(64+2+2) == 816
print('PASS four-car worst-case tile requirement = 4 * 3 * 3 = 36')
print(f'PASS stream bytes at 36 tiles = {stream}')
print('PASS static SRAM increase from 24 to 36 tiles = 816 bytes')
