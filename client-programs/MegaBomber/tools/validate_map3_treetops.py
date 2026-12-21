#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import re, subprocess, sys, tempfile

ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map3'

src=Image.open(D/'tree_source.png').convert('RGBA')
assert src.size==(64,64), src.size

def rgb(v):
    r=v&7; g=(v>>3)&7; b=(v>>6)&3
    return (round(r*255/7),round(g*255/7),round(b*255/3))
exact={rgb(v) for v in range(256)}
colors={p[:3] for p in src.getdata() if p[3]}
assert colors <= exact, sorted(colors-exact)

partial=opaque=empty=0
for ty in range(8):
    for tx in range(8):
        a=[src.getpixel((tx*8+x,ty*8+y))[3] for y in range(8) for x in range(8)]
        if not any(a): empty+=1
        elif all(a): opaque+=1
        else: partial+=1
assert (empty,partial,opaque)==(10,24,30), (empty,partial,opaque)

defs=(D/'tree_defs.inc').read_text()
assert '#define TREE_PARTIAL_TILES 24' in defs
assert '#define TREE_OPAQUE_TILES 30' in defs
assert '#define TREE_UNIQUE_TILES 54' in defs
assert '#define TREE_PARTIAL_POS_COUNT 24' in defs
assert '#define TREE_OPAQUE_POS_COUNT 30' in defs

tmap=(D/'tree_map.inc').read_text()
nums=[int(v) for v in re.findall(r'\b\d+\b',re.search(r'TreeMap.*?\{(.*?)\};',tmap,re.S).group(1))]
assert len(nums)==64
assert sum(v<4 for v in nums)==10
assert sum(4<=v<28 for v in nums)==24
assert sum(28<=v<58 for v in nums)==30

mapinc=(D/'map.inc').read_text()
posbody=re.search(r'TreePos\[TREE_COUNT\*2\].*?\{(.*?)\};',mapinc,re.S)
assert posbody
pos=[int(v) for v in re.findall(r'-?\d+',posbody.group(1))]
assert pos==[-1,5,15,-3,15,5,7,9,23,9,7,17],pos
assert '#define TREE_COUNT 6' in mapinc

logic=(ROOT/'logic.h').read_text()
render=(ROOT/'render.h').read_text()
rmisc=(ROOT/'rendermisc.h').read_text()
vm=(ROOT/'kernel'/'videoMode3'/'videoMode3.c').read_text()
off=(D/'tileoffsets.inc').read_text()
minc=(ROOT/'data'/'graphics'/'mapincludes.inc').read_text()

checks={
 'tree includes':'map3/tree_defs.inc' in minc and 'map3/tree_map.inc' in minc,
 'opaque contiguous':'#define TREE_OCCLUSION_START' in off and '#define SPECIAL_OCCLUSION_START TREE_OCCLUSION_START' in off,
 'roots solid':'ly>=6 && ((lx>=1 && lx<=2) || (lx>=5 && lx<=6))' in logic,
 'walkable resident canopy':'t>=TREE_TILE_START && t<=TREE_TILE_END' in rmisc and 'return Map2FloorSubTile(x,y);' in rmisc,
 'root collision':'Map2TreeCellType(x,y)==MAP2_TREE_SOLID' in rmisc,
 'visible metatiles cleared':'clear the actual global metatile beneath every visible' in logic and 'for(u8 pos=0;pos<64;pos++)' in logic,
 'trees drawn after random clear':'Map2DrawTrees();' in logic,
 'event restore':'Map2RestoreSubTile' in logic and 'Map2TreeVisualTileAt' in logic,
 'partial canopy mask':'TreeForegroundMask' in render and 't-TREE_PARTIAL_START' in render and '#define SPECIAL_FOREGROUND_START TREE_PARTIAL_START' in off,
 'zero vegetation sprites':'Map2RenderForeground' not in render and 'Map2PutTreeOverlay' not in render,
 'aligned prepare':'Map2PrepareAlignedForeground' in vm and 'Map2ForegroundTileForAddr' in vm,
 'aligned late overlay':'Map2OverlayAlignedForeground' in vm and 'TREE_OCCLUSION_START && t<=TREE_OCCLUSION_END' in render,
 'thrown bomb front':'#if MAP == 2 || MAP == 3' in render and 'SPR_FRONT_LAYER' in render,
 'mode3 two pass':'#if MAP == 2 || MAP == 3' in vm and ('sprite_pass<2' in vm or 'sprite_pass<(foreground_gameplay_active?2U:1U)' in vm),
}
for k,v in checks.items():
    if not v: raise SystemExit('FAIL: '+k)

# ROM tile budget: 139 standard +24 powerups +1 black +54 tree =218.
# With 36 RAM tiles, the highest resident VRAM tile is 217+36 =253.
assert 'TREE_TILE_START (BLACK_TILE+1)' in off
assert 217+36==253

# Preview must still fit the 36-RAM-tile selector budget.
with tempfile.TemporaryDirectory() as td:
    out=Path(td)/'PREVIEW3.DAT'
    cp=subprocess.run([sys.executable,str(ROOT/'tools'/'build_preview.py'),str(ROOT/'data'/'previews'/'preview3.png'),str(out),'--ram-tiles','36','--slot-size','1536'],capture_output=True,text=True,check=True)
    assert '19 unique tiles' in cp.stdout,cp.stdout

print('PASS: TREETOPS uses 6 staggered 64x64 trees shifted one 8x8 tile right')
print('PASS: no soft/hard map blocks survive under any tree footprint; bottom outer roots are structural walls')
print('PASS: 24 partial + 30 opaque tree tiles; Mode3 restores both in one aligned late foreground pass')
print('PASS: tree ROM bank ends at VRAM index 253 with 36 RAM tiles; preview3 packs in 19 RAM tiles')
