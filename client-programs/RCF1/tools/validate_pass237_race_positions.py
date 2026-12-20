#!/usr/bin/env python3
"""Pass237: grass/sand caps, softer car contact, race positions + badges."""
from pathlib import Path
import re, sys
R=Path(__file__).resolve().parents[1]
fails=0
def ok(n,c):
    global fails
    print(('PASS ' if c else 'FAIL ')+n); fails+=0 if c else 1
rd=lambda p:(R/p).read_text()
g=rd('RcProAm.c'); ph=rd('car_physics.c'); ct=rd('rcp_contact.c'); bn=rd('rcp_banner.c')

sp={m.group(1):tuple(map(int,m.group(2,3,4,5))) for m in re.finditer(r'/\* (\w+)\s*\*/ \{\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+) \}',ph)}
ok('grass caps top speed harder (cut 48/side = ~62% on full grass)', sp['grass'][0]==48)
ok('sand slows twice as hard as grass (cut and drag doubled)', sp['sand'][0]==2*sp['grass'][0] and sp['sand'][2]==2*sp['grass'][2])
ok('two sand sides still fit the 8-bit cut sum', 2*sp['sand'][0]<256)
ok('contact restitution 1/4 (was 1/2)', '(vn*5+4)>>3' in ct and '(vn*3+3)>>2' not in ct)
ok('sideways shove reduced (x1.5, cap 0x40)', 'LAT_GAIN_X2 3' in ct and 'LAT_MAX  0x40' in ct)
ok('contact uses one unit normal (2 divides) instead of 7 divides', ct.count('/(int16_t)k->dist')==2 and '/k->dist' not in ct)

ok('positions compare lap*256+wp words with 2-point hysteresis',
   'const uint16_t *v=(const uint16_t *)race_prog;' in g and 'v[b]>(uint16_t)(v[a]+flash)' in g and
   '_Static_assert(sizeof(RcpProgress)==2 && RCP_LINE_N<256u' in g)
ok('positions start sorted at race start, update only after GO',
   'positions_init();' in g and 'if(go){\n                positions_update();' in g)
ok('a swap flashes both cars (gained / lost)', 'pos_flash[b]=(uint8_t)(POS_FLASH_FRAMES|POS_GAINED);' in g and 'pos_flash[a]=POS_FLASH_FRAMES;' in g)
ok('badge: new position digit over the car, 1 frame on / 1 off',
   "!(frame&1u)" in g and 'b->x=(uint8_t)(slots[i].x+4u)' in g and 'RCP_PFRAME_POS1+k' in g)
ok('badges use slots 4..7, drawn after the cars, before particles',
   '#define RCP_BADGE_SLOT0 TEST_CAR_COUNT' in g and '(i>=RCP_CAR_SLOTS)?7u' in g)
ok('badge ink colour passed to the particle blitter', '(ci==7u)?ink:pgm_read_byte(&particle_pal[ci])' in g)
ok('banner rows come from the SPI GUI bank (no RLE table in flash)',
   'RCP_GUI_LAYOUT_SPI' in bn and 'banner_runs' not in bn and 'banner_layout_rle.h' not in bn)

mp=R/'default/RcProAm.map'
if mp.exists():
    t=mp.read_text()
    end=int(re.search(r'0x([0-9a-f]+)\s+(?:PROVIDE \()?__bss_end\b',t).group(1),16)-0x800000
    d=re.search(r'^\.data\s+0x[0-9a-f]+\s+0x([0-9a-f]+) load address 0x([0-9a-f]+)',t,re.M)
    ok(f'linked SRAM leaves {0x1100-end} stack bytes (>=280)', 0x1100-end>=280)
    ok(f'application flash {int(d[1],16)+int(d[2],16)}/61440 bytes', int(d[1],16)+int(d[2],16)<=61440)
print('FAILURES',fails); sys.exit(1 if fails else 0)
