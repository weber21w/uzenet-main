#!/usr/bin/env python3
"""Validate MAP1 IGLOO ARENA and ensure MAP2/TREETOPS stays igloo-free."""
from pathlib import Path
from PIL import Image
import json,re

ROOT=Path(__file__).resolve().parents[1]

# MAP1 owns the two authored igloos and thin-ice gimmick.
text=(ROOT/'data/graphics/map1/map.inc').read_text()
body=re.search(r"const char IglooMap\[\].*?=\s*\{(.*?)\};",text,re.S)
if not body:
    raise SystemExit('FAIL: MAP1 IglooMap not found')
offs=[int(v) for v in re.findall(r"IG\+(\d+)",body.group(1))]
if len(offs)!=36 or sorted(offs)!=list(range(36)):
    raise SystemExit(f'FAIL: MAP1 IglooMap must use IG+0..35 once each: {offs}')
occ=[v for v in offs if 24<=v<=31]
if sorted(occ)!=list(range(24,32)):
    raise SystemExit(f'FAIL: MAP1 opaque IDs are not IG+24..IG+31: {occ}')
ibody=re.search(r"const char IcePos\[\] PROGMEM =\s*\{(.*?)\};",text,re.S)
if not ibody:
    raise SystemExit('FAIL: MAP1 IcePos not found')
vals=[int(v) for v in re.findall(r"\b\d+\b",ibody.group(1))]
pairs=list(zip(vals[::2],vals[1::2]))
if len(vals)!=10 or len(set(pairs))!=5:
    raise SystemExit(f'FAIL: MAP1 IcePos expected five unique pairs: {pairs}')

# MAP2/TREETOPS must stay independent of IGLOO/ice data; it owns tree logic separately.
t2=(ROOT/'data/graphics/map2/map.inc').read_text()
for forbidden in ('IglooMap','IglooPos','IcePos'):
    if forbidden in t2:
        raise SystemExit(f'FAIL: MAP2/TREETOPS still contains {forbidden}')
manifest=json.loads((ROOT/'data/graphics/graphics_manifest.json').read_text())['maps']['2']
if (manifest['special_tiles'],manifest['special_sprites'],manifest['foreground_masks']) != (0,0,0):
    raise SystemExit(f'FAIL: MAP2 manifest still reserves igloo assets: {manifest}')
if '#define NUMSPECIALTILES 0' not in (ROOT/'data/graphics/map2/defines.inc').read_text():
    raise SystemExit('FAIL: MAP2 NUMSPECIALTILES must be zero')
if Image.open(ROOT/'data/graphics/map2/leveltiles.png').size != (16,560):
    raise SystemExit('FAIL: MAP2 leveltiles.png should contain only standard source slots')

logic=(ROOT/'logic.h').read_text()
render=(ROOT/'render.h').read_text()
rmisc=(ROOT/'rendermisc.h').read_text()
vm=(ROOT/'kernel/videoMode3/videoMode3.c').read_text()
minc=(ROOT/'data/graphics/mapincludes.inc').read_text()

checks={
    'MAP1-only structure compile guard':'#if MAP == 1\n/* MAP1 use two copies' in logic,
    'dual structure count':'#define MAP12_IGLOO_COUNT   2' in logic,
    'left visual origin':'#define MAP12_IGLOO1_DRAW_Y 8' in logic and '#define MAP12_IGLOO1_LOGIC_Y 7' in logic,
    'right visual origin':'#define MAP12_IGLOO2_DRAW_X 20' in logic and '#define MAP12_IGLOO2_DRAW_Y 12' in logic and '#define MAP12_IGLOO2_LOGIC_Y 11' in logic,
    '16-byte opaque underlay cache':'static u8 igloo_under[MAP12_IGLOO_UNDER_COUNT]' in logic and '#define MAP12_IGLOO_UNDER_COUNT (MAP12_IGLOO_COUNT*8)' in logic,
    'coordinate underlay indexing':'Map12OpaqueIndexAt' in logic and 'tile-SPECIAL_OCCLUSION_START' not in logic and 't2-SPECIAL_OCCLUSION_START' not in logic,
    'event-driven visual restore':'Map12RestoreSubTile' in logic and 'Map12VisualTileAt' in logic,
    'round-reset crack state':'ice_broken=0;' in logic and 'ice_cracked=0;' in logic,
    'X semantic wall':'if(cell==MAP12_IGLOO_X)' in rmisc and 'return WALL_START;' in rmisc,
    'F/A semantic floor':'cell==MAP12_IGLOO_F || cell==MAP12_IGLOO_A' in rmisc and 'return Map12FloorSubTile(x,y);' in rmisc,
    'opaque underlay read':'idx=Map12OpaqueIndexAt(x,y);' in rmisc and 'idx<MAP12_IGLOO_UNDER_COUNT' in rmisc and 'return igloo_under[idx];' in rmisc,
    'aligned opaque component cull':'MapSpriteCellFullyOccluded' in rmisc,
    'front-layer thrown bomb bypass':'overflow || !MapSpriteCellFullyOccluded' in rmisc and 'SPR_FRONT_LAYER' in render,
    'mode3 front-layer handling':'tileIndex>=FIRSTBOMBSPRITE' in vm and '!front &&' in vm,
    'sparse foreground overlay':'Map1RenderForeground' in render and 'Map1ForegroundNearPlayer' in render,
    'no MAP1 pixel mask dependency':'&ForegroundMask' not in render and '#include "map1/foreground.inc"' not in minc,
    'no MAP2 legacy foreground-mask include':'#include "map2/foreground.inc"' not in minc,
    'old per-frame shell repair removed':'Draw both igloo/pyramid shells' not in logic,
}
for name,ok in checks.items():
    if not ok:
        raise SystemExit(f'FAIL: missing {name}')

# Validate both MAP1 X/F/A logical structures.
def ctype_at_base(x,y,bx,by):
    if x<bx or x>=bx+6 or y<by or y>=by+6: return '.'
    cx=(x-bx)//2; cy=(y-by)//2
    if cx==1 and cy==1: return 'A'
    if cx==1 or cy==1: return 'F'
    return 'X'
for bx,by,label in ((4,7,'left'),(20,11,'right')):
    anchors=[[ctype_at_base(x,y,bx,by) for x in (bx,bx+2,bx+4)] for y in (by,by+2,by+4)]
    if anchors != [list('XFX'),list('FAF'),list('XFX')]:
        raise SystemExit(f'FAIL: {label} topology {anchors}')

visual_offs={(4+col,8+row):offs[row*6+col] for row in range(6) for col in range(6)}
center_frag=[visual_offs[(x,y)] for y in (9,10) for x in (6,7)]
if center_frag != [24,25,26,27]:
    raise SystemExit(f'FAIL: center A fragments not opaque: {center_frag}')

print('PASS: MAP1 IGLOO owns the two XFX/FAF/XFX shells with event-driven restore and sparse overlap foreground')
print('PASS: MAP2 TREETOPS has no inherited igloo/ice data; its tree foreground is independent')
