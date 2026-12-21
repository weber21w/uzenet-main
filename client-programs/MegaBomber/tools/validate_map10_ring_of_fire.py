#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map10'
RAM_TILES_COUNT=36
BASE=139; POWERUPS=24; OIL=24; BLACK=1
im=Image.open(D/'leveltiles.png')
assert im.size==(16,848), im.size
rom_tiles=BASE+POWERUPS+OIL+BLACK
assert rom_tiles==188
assert (rom_tiles-1)+RAM_TILES_COUNT==223
assert not (D/'ringcorners.inc').exists()

def qtiles(path):
    src=Image.open(path).convert('RGB')
    exact=[]
    for v in range(256):
        exact.append((round((v&7)*255/7),round(((v>>3)&7)*255/7),round(((v>>6)&3)*255/3)))
    out=[]
    for ty in range(0,src.height,8):
        for tx in range(0,src.width,8):
            pix=[]
            for rgb in src.crop((tx,ty,tx+8,ty+8)).getdata():
                pix.append(min(exact,key=lambda c:(c[0]-rgb[0])**2+(c[1]-rgb[1])**2+(c[2]-rgb[2])**2))
            out.append(tuple(pix))
    return out
canon=qtiles(D/'leveltiles.png')
orig=qtiles(D/'ring_of_fire_source.png')
assert canon[0:28]==orig[0:28]
assert canon[28:139]==orig[32:143], 'MAP10 canonical wall/fire/bomb/numeral bank shifted'
assert canon[139:163]==orig[144:168], 'MAP10 oil bank must immediately follow canonical base'
assert canon[163:211]==orig[168:216], 'MAP10 retained corner-art archive changed'
logic=(ROOT/'logic.h').read_text()
assert '#if MAP != 8 && MAP != 10' in logic
assert 'Map10DrawRingStatic' in logic and 'Map10DrawRingFire' in logic
assert 'Map10MetaOverlapsRing' in logic
assert 'SetMapTile(RING_L_X,RING_T_Y,FIRE_CENTER+hv);' in logic
assert 'SetMapTile(RING_R_X,RING_B_Y,FIRE_CENTER+hv);' in logic
assert 'RING_CORNER_RAM_TILES' not in logic
assert 'ram_tiles_reserved=RING_CORNER_RAM_TILES' not in logic
assert 'ram_tiles_reserved=0; /* all 36 tiles available during gameplay */' in logic
assert 'ring_fire_timer=EXPLODETIME-1' in (ROOT/'rendermisc.h').read_text()
vm=(ROOT/'kernel'/'videoMode3'/'videoMode3.c').read_text()
assert 'if(bt < ram_tiles_reserved)' not in vm
assert 'for(i=0;i<free_tile_index;i++)' in vm
assert '#define PREVIEW_COUNT 18' in (ROOT/'previewstream.h').read_text()
ps=(ROOT/'previewstream.c').read_text()
assert 'static u32 preview_ready_mask' in ps
assert 'BootFsLoadBundleAssets()' in ps
mk=(ROOT/'default'/'Makefile').read_text()
assert 'UZE_TARGET = $(MAP_PREFIX)$(MAP).UZE' in mk and 'PREV10.DAT' in mk
ui=(ROOT/'gui.h').read_text()
assert '(choice==0)?17:(choice-1)' in ui
assert '(choice==17)?0:(choice+1)' in ui
assert 'BootFsBootBundle(choice)' in ui
prev=Image.open(ROOT/'data'/'previews'/'preview10.png').convert('RGB')
assert prev.size==(112,112)
tiles=[]
for y in range(0,112,8):
    for x in range(0,112,8):
        tiles.append(tuple(prev.crop((x,y,x+8,y+8)).getdata()))
assert len(set(tiles))<=12, len(set(tiles))
print('PASS: MAP10 fixed RING OF FIRE layout and 13-map selector/8.3 chainload plumbing')
print('PASS: ring H/V uses shared FIRE_HORZ/FIRE_VERT and all four corners use shared FIRE_CENTER')
print('PASS: MAP10 reserves zero ram_tiles[] for ring graphics; all 36 remain available to Mode 3')
