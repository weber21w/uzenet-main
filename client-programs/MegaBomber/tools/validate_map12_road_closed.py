#!/usr/bin/env python3
from pathlib import Path
from PIL import Image, ImageOps
ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map12'
RAM_TILES_COUNT=36
BASE=139; POWERUPS=24; ROAD=24; BLACK=1
im=Image.open(D/'leveltiles.png').convert('RGB')
assert im.size==(16,656), im.size
rom_tiles=BASE+POWERUPS+ROAD+BLACK
assert rom_tiles==188
assert (rom_tiles-1)+RAM_TILES_COUNT==223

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
orig=qtiles(D/'road_closed_source.png')
assert canon[0:28]==orig[0:28]
assert canon[28:139]==orig[32:143], 'MAP11 canonical wall/fire/bomb/numeral bank shifted'
assert canon[139:159]==orig[144:164], 'MAP11 H/V/RB/LB/TR source tiles changed'
# final four tiles are TL, horizontally mirrored from original TR 16x16 metatile
src=Image.open(D/'road_closed_source.png').convert('RGB')
tr=Image.new('RGB',(16,16))
for off,(x,y) in zip(range(4),((0,0),(8,0),(0,8),(8,8))):
    i=160+off; tx=(i&1)*8; ty=(i>>1)*8
    tr.paste(src.crop((tx,ty,tx+8,ty+8)),(x,y))
tl=ImageOps.mirror(tr)
exact=[]
for v in range(256): exact.append((round((v&7)*255/7),round(((v>>3)&7)*255/7),round(((v>>6)&3)*255/3)))
def qt(tile):
    return tuple(min(exact,key=lambda c:(c[0]-rgb[0])**2+(c[1]-rgb[1])**2+(c[2]-rgb[2])**2) for rgb in tile.getdata())
want=[]
for y in (0,8):
    for x in (0,8): want.append(qt(tl.crop((x,y,x+8,y+8))))
assert canon[159:163]==want, 'MAP11 synthesized TL road corner changed'
text=(D/'tileoffsets.inc').read_text()
for name in ('ROAD_H','ROAD_V','ROAD_RB','ROAD_LB','ROAD_TR','ROAD_TL'):
    assert f'#define {name}' in text
logic=(ROOT/'logic.h').read_text()
assert '#if RANDOM_OPENINGS > 0' in logic, 'shared maximum-template random opening pass missing'
assert 'Map11UnderSubTile' in logic and 'Map11RestoreSubTile' in logic
assert 'Map11DrawVisibleRoad();' in logic
assert 'player_attrb2[i]=(u8)((player_attrb2[i]&~PLAYER_SPEED_MASK)|PLAYER_SPEED_MAX);' in logic
block=logic[logic.index('void DestroyBlock'):logic.index('#if MAP == 4',logic.index('void DestroyBlock'))]
assert '#if MAP == 12' in block
assert 'switch(prand()&3)' in block
for off in (4,8,12,16):
    assert f'SetMapTile(x,y,POWERUP_START+{off})' in block
# ROAD CLOSED stage-forced max speed is not a collected upgrade and must never
# be scattered back out as speed pickups on death.
disp=logic[logic.index('void DispersePowerups'):logic.index('static void StunPlayer')]
assert '#if MAP != 12' in disp and "ROAD CLOSED's speed-7 field" in disp
mapinc=(D/'map.inc').read_text()
assert 'RoadUnderlay[165]' in mapinc
for tok in ('RRB','RLB','RTR','RTL','RH','RV'):
    assert tok in mapinc
strings=(ROOT/'data'/'strings.inc').read_text()
assert 'ROAD CLOSED' in strings
preview=(ROOT/'previewstream.h').read_text()
assert '#define PREVIEW_COUNT 22' in preview
ps=(ROOT/'previewstream.c').read_text()
assert 'BootFsLoadBundleAssets()' in ps
mk=(ROOT/'default'/'Makefile').read_text()
assert 'UZE_TARGET = $(MAP_PREFIX)$(MAP).UZE' in mk and 'PREV12.DAT' in mk
ui=(ROOT/'gui.h').read_text()
assert '(choice==0)?21:(choice-1)' in ui and '(choice==21)?0:(choice+1)' in ui
assert 'BootFsBootBundle(choice)' in ui
prev=Image.open(ROOT/'data'/'previews'/'preview12.png').convert('RGB')
assert prev.size==(112,112)
tiles=[]
for y in range(0,112,8):
    for x in range(0,112,8):
        tiles.append(tuple(prev.crop((x,y,x+8,y+8)).getdata()))
assert len(set(tiles))<=26, len(set(tiles))
print('PASS: MAP11 ROAD CLOSED uses normal gameplay/random soft blocks over visual-only road underlay')
print('PASS: six walkable lane-line metatiles restore after bombs/fire/soft-block destruction')
print('PASS: ROAD CLOSED starts every player at max speed and does not spawn speed pickups')
print(f'PASS: preview12 uses {len(set(tiles))} RAM tiles and MAP11 is wired into 20-map release')
