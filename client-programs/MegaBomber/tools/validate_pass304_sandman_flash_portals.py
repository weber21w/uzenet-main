#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import re

R=Path(__file__).resolve().parents[1]
D=R/'data'/'graphics'/'map5'

# User-approved reduced-detail Sand Man: same 6x6 x two-frame source, with
# only the four warning-eye cells changing between frames.
im=Image.open(D/'sandman.png').convert('RGB')
assert im.size==(48,96)
slots=[]
for ty in range(0,96,8):
    for tx in range(0,48,8):
        slots.append(tuple(im.crop((tx,ty,tx+8,ty+8)).getdata()))
unique=[]
for t in slots:
    if t not in unique: unique.append(t)
assert len(unique)==20, len(unique)
assert [i for i in range(36) if slots[i]!=slots[36+i]]==[25,26,27,28]
assert '#define SANDMAN_UNIQUE_TILES 20' in (D/'sandman_defs.inc').read_text()

# All three 2x2 portal frames are now ordinary MapTiles[] flash art.
assert '#define NUMSPECIALTILES 12' in (D/'defines.inc').read_text()
off=(D/'tileoffsets.inc').read_text()
for s in ('#define NUM_SPECIAL_TILES 12','#define MAP4_PORTAL0 (SPECIAL_START+0)',
          '#define MAP4_PORTAL1 (SPECIAL_START+4)','#define MAP4_PORTAL2 (SPECIAL_START+8)',
          '#define SANDMAN_TILE_START (SPECIAL_END+1)'):
    assert s in off, s
assert 'MAP4_PORTAL_RAM_BASE' not in off
assert not (D/'portal_quadrants.inc').exists()
assert (D/'specialtiles.inc').read_text().count('/* tile ')==12

# Final timer-row-stripped MapTiles layout: 128 common + 20 powerups +
# 12 portals + 20 Sand Man = 180 ROM tiles, max visible ID 179+36=215.
tiles=(D/'tiles.inc').read_text()
assert tiles.count('/* tile ')==128
assert '#include "../powerups.inc"' in tiles
assert '#include "specialtiles.inc"' in tiles
assert '#include "sandman_tiles.inc"' in tiles
assert 'Shared all-black status-row tile' not in tiles
assert 179+36==215 and 215<=255

logic=(R/'logic.h').read_text()
rmisc=(R/'rendermisc.h').read_text()
render=(R/'render.h').read_text()
video=(R/'kernel'/'videoMode3'/'videoMode3.c').read_text()
gui=(R/'gui.h').read_text()
assert 'Map4PortalDrawFrame(0,true);' in logic
assert 'Map4PortalDrawFrame(sand_portal_frame,false);' in logic
assert 'ram_tiles_limit=RAM_TILES_COUNT;' in logic
assert 'Map4PortalLoadFrame' not in logic
assert 'ram_tiles_restore' not in logic[logic.index('static void Map4PortalDrawFrame'):logic.index('static void Map4PortalInstall')]
assert 't>=MAP4_PORTAL0 && t<=MAP4_PORTAL_LAST' in rmisc
assert 'MAP4_PORTAL_OVERLAY_FIRST_SPRITE+(sand_portal_frame<<2)' in render
assert 'MAP4_PORTAL0+portalTile' in video
assert 'LEVEL_PORTAL_RAM_BASE' not in video
assert 'immutable portal tiles' not in gui

print('PASS: pass304 uses the approved 20-tile Sand Man, 12 flash portal tiles, and reserves zero portal ram_tiles')
print('PASS: final MAP5 tile bank is 180 tiles; highest ROM-backed VRAM ID with 36 RAM tiles is 215')
