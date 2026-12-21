#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import re
r=Path(__file__).resolve().parents[1]
mi=(r/'data/graphics/mapincludes.inc').read_text(); assert '#elif MAP == 20' in mi and 'valid: 0..21' in mi
st=(r/'data/strings.inc').read_text(); assert 'MYSTERY CART' in st and 'levelNameOffset[22]' in st
bu=(r/'bundle.h').read_text(); assert 'MB_BUNDLE_MAP_COUNT          22U' in bu and 'MB_BUNDLE_PREVIEW_COUNT      22U' in bu
lo=(r/'logic.h').read_text(); assert lo.index('static void MysteryReset(void);') < lo.index('void LoadLevel()') < lo.index('static void MysteryReset(void){')
for q in [
    'MYSTERY_SEGMENTS 4','MYSTERY_PHASE_PARKED','MYSTERY_PHASE_ENTER',
    'MYSTERY_PHASE_OUTBOUND','MYSTERY_PHASE_SINK','MYSTERY_PHASE_HIDE',
    'MYSTERY_PHASE_RISE','MYSTERY_PHASE_INBOUND','MYSTERY_PHASE_EXIT',
    'MysteryTryEnter','mystery_cart.owner=255','mystery_cart.phase=MYSTERY_PHASE_PARKED',
    'MysteryPortalOverlay','MysteryDrawPortals','Map20RestoreSubTile',
    'base==PLAYERSTART || base==BLOCK_START','MYSTERY_CART_STOP',
    'MysteryTriggerRestingBombsAtPixel','MysteryDebrisRender','MYSTERY_DEBRIS_FIRST_SPRITE',
    'ram_tiles_limit=RAM_TILES_COUNT','if(++mystery_cart.portal_frame>=3)',
    'MYSTERY_PORTAL_SPRITE_BASE+(mystery_cart.portal_frame<<2)',
]: assert q in lo,q
assert 'MYSTERY_PORTAL_RAM_BASE' not in lo
assert 'MysteryPortalLoadFrame' not in lo and 'MysteryPortalInstall' not in lo
assert 'mystery_cart.phase=MYSTERY_PHASE_RIDE' not in lo
assert '#if MAP == 4 || MAP == 20' in (r/'input.h').read_text()
assert '#if MAP == 4 || MAP == 20' in (r/'render.h').read_text()

src=Image.open(r/'data/graphics/map20/leveltiles.png')
assert src.size==(16,704),src.size
sp=(r/'data/graphics/sprites.inc').read_text(); assert '#if MAP == 20\n#include "map20/packed_specialsprites.inc"' in sp
fr=(r/'data/graphics/frames.inc').read_text(); assert '#if MAP == 4 || MAP == 20' in fr
assert '#elif MAP == 20\n#include "map20/specialframes.inc"' in fr
ps=(r/'data/graphics/map20/packed_specialsprites.inc').read_text(); assert ps.count('/* packed tile ')==12
ss=(r/'data/graphics/map20/specialsprites.inc').read_text(); assert 'Warp overlay aliases MapTiles[]' in ss
assert 'MYSTERY_PORTAL_SPRITE_BASE (FIRSTSPECIALSPRITE+12)' in lo
vm=(r/'kernel/videoMode3/videoMode3.c').read_text()
assert '(MYSTERY_PORTAL0+portalTile)' in vm and 'pgm_read_byte(p)' in vm
assert 'MYSTERY_PORTAL_RAM_BASE' not in vm
assert '#if MAP == 5\n                        /* MAP5 portal backgrounds' in vm

mp=(r/'data/graphics/map20/map.inc').read_text(); assert mp.count('MYSTERY_PORTAL0')>=1
routes=[
    [(4,2),(5,2),(6,2),(7,2),(8,2),(8,3),(8,4),(9,4)],
    [(2,2),(2,3),(2,4),(3,4),(4,4),(5,4)],
    [(9,8),(8,8),(7,8),(6,8),(5,8),(4,8),(4,7),(4,6),(5,6)],
    [(12,3),(12,4),(12,5),(12,6),(11,6),(10,6),(9,6)],
]
portals={(9,4),(5,4),(5,6),(9,6)}
for route in routes:
    assert route[-1] in portals
    for a,b in zip(route,route[1:]): assert abs(a[0]-b[0])+abs(a[1]-b[1])==1

off=(r/'data/graphics/map20/tileoffsets.inc').read_text()
assert 'NUM_SPECIAL_TILES 40' in off
assert '#define MYSTERY_PORTAL0 (SPECIAL_START+0)' in off
assert '#define MYSTERY_PORTAL2 (MYSTERY_PORTAL1+4)' in off
assert '#define MYSTERY_TRACK_V  (SPECIAL_START+12)' in off
assert '#define MYSTERY_CART_STOP (SPECIAL_START+36)' in off
assert 'MYSTERY_PORTAL_RAM_BASE' not in off
assert 199+36 <= 255

# Generated special bank begins with the three authored 16x16 warp frames.
def rgb(v): return (round((v&7)*255/7),round(((v>>3)&7)*255/7),round(((v>>6)&3)*255/3))
EX={rgb(v):v for v in range(256)}; PAL=[(v,rgb(v)) for v in range(256)]
im=src.convert('RGB'); pix=[]
for c in im.getdata():
    v=EX.get(c)
    if v is None:
        rr,gg,bb=c; v=min(PAL,key=lambda z:(z[1][0]-rr)**2+(z[1][1]-gg)**2+(z[1][2]-bb)**2)[0]
    pix.append(v)
def cell(n):
    out=[]; y0=n*16
    for ty in range(2):
      for tx in range(2):
        for y in range(8):
          a=(y0+ty*8+y)*16+tx*8; out += pix[a:a+8]
    return out
special=[int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]{2})',(r/'data/graphics/map20/specialtiles.inc').read_text())]
assert len(special)==40*64
assert special[:12*64]==sum((cell(n) for n in range(34,37)),[])
assert not (r/'data/graphics/map20/portal_anim.inc').exists()
assert (r/'data/previews/preview20.png').exists()
print('PASS: MAP20 uses 3 flash warp frames from leveltiles.png, no reserved portal ram_tiles, and shared packed cart/debris sprites')
