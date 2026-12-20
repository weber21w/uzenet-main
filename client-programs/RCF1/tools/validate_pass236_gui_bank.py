#!/usr/bin/env python3
"""Pass236: GUI art (banner lettering, menu font) in SPI RAM; SRAM recovery."""
from pathlib import Path
import re, sys
R=Path(__file__).resolve().parents[1]
fails=0
def ok(n,c):
    global fails
    print(('PASS ' if c else 'FAIL ')+n); fails+=0 if c else 1
rd=lambda p:(R/p).read_text()
g=rd('RcProAm.c'); fe=rd('rcp_frontend.c'); ld=rd('audio/m18_audio_loader_simple.c')
mk=rd('default/Makefile'); gh=rd('assets/gui_bank.h'); th=rd('assets/track_assets.h'); bh=rd('assets/banner_tiles.h')
bank=(R/'assets/gui_bank.bin').read_bytes()
num=lambda name,h=gh:int(re.search(name+r'\s+(0x[0-9a-fA-F]+|\d+)',h).group(1),0)
spi,sectors,sum16,count,font=(num('RCP_GUI_SPI'),num('RCP_GUI_SECTORS'),num('RCP_GUI_SUM16'),
                               num('RCP_GUI_ART_COUNT'),num('RCP_GUI_FONT_BASE'))

ok('GUI bank is whole sectors and matches its header', len(bank)==sectors*512 and sum(bank)&0xffff==sum16 and count*64<=len(bank))
ok('GUI bank sits in free SPI RAM (0x6000..0x7fff)', spi==0x6000 and spi+len(bank)<=0x8000)
ok('GUI bank and track catalog appended to RCPROAM.UZE', '--map ../assets/gui_bank.bin ../assets/track_catalog.bin ../assets/results_bank.bin --output' in mk)
ok('boot loader copies it to RCP_GUI_SPI and checks the combined sum',
   'load_dst=RCP_GUI_SPI;' in ld and '+RCP_GUI_SECTORS+RCP_TRACK_SECTORS+RCP_RESULTS_SECTORS);' in ld and '(uint16_t)(RCP_GUI_SUM16+RCP_TRACK_SUM16+RCP_RESULTS_SUM16)' in ld)

ft=int(re.search(r'RCP_BANNER_TILE_COUNT (\d+)u',bh).group(1))
ok('flash keeps only fill/lamp/E banner tiles', ft<=23 and f'#define RCP_BANNER_FLASH_TILES {ft}u' in th)
ok('banner_tiles.inc matches the flash count', len(re.findall(r'0x[0-9a-f]{2}',rd('assets/banner_tiles.inc')))==ft*64)

ofs=[int(v) for v in re.search(r'rcp_banner_gui_ofs\[[^\]]*\] PROGMEM=\{([^}]*)\}',gh).group(1).split(',')]
pairs=[tuple(map(int,m)) for m in re.findall(r'\{(\d+),(\d+)\}',gh.split('rcp_banner_gui[][2]',1)[1])]
states=num('RCP_BANNER_STATES',bh)
ok('overlay table covers countdown and lap strips', len(ofs)==states+1 and ofs[-1]==len(pairs))
ok('countdown references banner art; lap strips reuse font art', all(a<font for _,a in pairs[:ofs[3]]) and all(font<=a<count or 250<=a<=254 for _,a in pairs[ofs[3]:]))
ok('overlay cells are row-major within each state',
   all(pairs[i][0]<pairs[i+1][0] for s in range(states) for i in range(ofs[s],ofs[s+1]-1)))
pool=int(re.search(r'RCPROAM_RAM_TILES \?= (\d+)',mk).group(1))
ok(f'READY lettering + four 2x2 grid cars fit the {pool}-tile pool', max(ofs[s+1]-ofs[s] for s in range(3))+16<=pool)
ok('GUI cache bound covers the largest state', max(ofs[s+1]-ofs[s] for s in range(states))<=int(re.search(r'#define RCP_GUI_MAX (\d+)u',g).group(1)))

# The SPI font reproduces Pass234's 5x7 column font exactly.
FONT5=[(126,17,17,17,126),(127,73,73,73,54),(62,65,65,65,34),(127,65,65,34,28),(127,73,73,73,65),(127,9,9,9,1),
 (62,65,73,73,122),(127,8,8,8,127),(65,65,127,65,65),(32,64,65,63,1),(127,8,20,34,65),(127,64,64,64,64),
 (127,2,12,2,127),(127,4,8,16,127),(62,65,65,65,62),(127,9,9,9,6),(62,65,81,33,94),(127,9,25,41,70),
 (70,73,73,73,49),(1,1,127,1,1),(63,64,64,64,63),(31,32,64,32,31),(63,64,56,64,63),(99,20,8,20,99),
 (3,4,120,4,3),(97,81,73,69,67)]
good=True
for i,cols in enumerate(FONT5):
    t=bank[(font+i)*64:(font+i+1)*64]
    want=[0x49]*64
    for c,bits in enumerate(cols):
        for r in range(7):
            if bits&(1<<r): want[r*8+c+1]=0xff
    good&=list(t)==want
ok('SPI font tiles reproduce the Pass234 5x7 font', good)
ok('menus and overviews load reusable artwork from SD without flash fonts',
   'RCP_OVERVIEW_ART:RCP_MENU_ART_SPI' in fe and '2048u,rcproam_vm_ram_tiles' in fe and 'font[26][5]' not in fe)

ok('GUI cells claim before cars and keep their art between frames',
   g.index('/* GUI cells claim first') < g.index('uint8_t i=(k<RCP_CAR_SLOTS && mux_phase)') and
   'init_ram_tile_backgrounds(map_tile_x,map_tile_y,gui_have);' in g)
ok('GUI fetches capped per frame; deadline path forgets the cache',
   'RCP_GUI_LOADS_PER_FRAME' in g and 'gui_have=0;                         /* GUI fetches did not happen */' in g)
ok('race start forgets cached GUI tiles (menu reused the pool)', 'gui_have=0;                       /* RAM tiles were reused' in g)
ok('lettering slides with the banner', 'gui_shift++;' in g)
import json
tracks=json.loads(rd('assets/track_catalog.json'))['tracks']
ok('all SD grids sit on the 8-px tile grid', all(len(t['grid'])==4 and all(x%8==0 and y%8==0 for x,y in t['grid']) for t in tracks))
ok('sprite footprints are frame scratch in the edge-pixel cache', '#define spr_fc (rcproam_vm_edge_pixels)' in g)

mp=R/'default/RcProAm.map'
if mp.exists():
    t=mp.read_text()
    end=int(re.search(r'0x([0-9a-f]+)\s+(?:PROVIDE \()?__bss_end\b',t).group(1),16)-0x800000
    d=re.search(r'^\.data\s+0x[0-9a-f]+\s+0x([0-9a-f]+) load address 0x([0-9a-f]+)',t,re.M)
    ok(f'linked SRAM leaves {0x1100-end} stack bytes (>=280)', 0x1100-end>=280)
    ok(f'application flash {int(d[1],16)+int(d[2],16)}/61440 bytes', int(d[1],16)+int(d[2],16)<=61440)
print('FAILURES',fails); sys.exit(1 if fails else 0)
