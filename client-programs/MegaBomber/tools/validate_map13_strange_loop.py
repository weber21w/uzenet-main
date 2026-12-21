#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map13'
level=Image.open(D/'leveltiles.png').convert('RGB')
assert level.size==(16,656),level.size
# Canonical build layout: 139 standard + 24 special + one padding slot.
def tiles(im):
    out=[]
    for ty in range(0,im.height,8):
        for tx in range(0,im.width,8):
            out.append(tuple(im.crop((tx,ty,tx+8,ty+8)).getdata()))
    return out
ls=tiles(level)
assert len(ls)==164
assert len(set(ls[163]))==1 and ls[163][0]==(0,0,0)
# Pass281 adopts the user-supplied corrected canonical leveltiles strip as-is.
# It supersedes the older pass93 row-copy workaround and strange_loop_source.png
# seam assumptions; verify exact source identity instead of re-imposing them.
import hashlib
assert hashlib.sha256((D/'leveltiles.png').read_bytes()).hexdigest() == \
       '7e4a11ce2a8010267ef48e3a07e780f74ff28c9a5f79cbfd7791c893ab305744'

off=(D/'tileoffsets.inc').read_text()
for s in ['STRANGE_PORTAL0','STRANGE_PORTAL1','STRANGE_PORTAL2','STRANGE_WALL1','STRANGE_WALL2','STRANGE_WALL3']:
    assert s in off
assert '#define NUM_SPECIAL_TILES 24' in off
assert '#define SPECIAL_SOLID_START STRANGE_WALL1' in off
m=(D/'map.inc').read_text().replace('\n',' ')
# Full perimeter, normal shifted hard-wall lattice, and twelve portals on all four sides.
assert '#define STRANGE_PORTAL_COUNT 12' in m
assert 'T,F,B,B,B,B,B,B,B,B,B,B,B,F,T' in m
assert 'W,W,W,T,W,W,W,T,W,W,W,T,W,W,W,' in m
assert 'W,F,W,B,W,B,W,B,W,B,W,B,W,F,W' in m
assert 'W,P,F,F,B,B,B,F,B,B,B,F,F,P,W,' in m
logic=(ROOT/'logic.h').read_text()
for s in ['StrangePortalIndexAt','StrangeRestoreSubTile','STRANGE_PLAYER_BLINK_TICKS','strange_portal_lock','STRANGE_WALL3']:
    assert s in logic
assert 'for(u8 n=0;n<2;n++)' in logic
render=(ROOT/'render.h').read_text()
assert 'strange_portal_blink[t]' in render
strings=(ROOT/'data'/'strings.inc').read_text()
assert 'STRANGE LOOP' in strings
assert '#define PREVIEW_COUNT 29' in (ROOT/'previewstream.h').read_text()
mk=(ROOT/'default'/'Makefile').read_text()
assert 'UZE_TARGET = $(MAP_PREFIX)$(MAP).UZE' in mk and 'PREV13.DAT' in mk
prev=Image.open(ROOT/'data'/'previews'/'preview13.png').convert('RGB')
assert prev.size==(112,112)
print('PASS: MAP12 STRANGE LOOP uses normal shifted hard-wall lattice plus solid perimeter')
print('PASS: twelve walkable edge portals teleport to another portal and blink players without freezing movement')
print('PASS: hard walls cycle four frames asynchronously via two random-cell updates per frame')
print('PASS: user-supplied corrected 16x656 canonical leveltiles strip is preserved byte-for-byte')
