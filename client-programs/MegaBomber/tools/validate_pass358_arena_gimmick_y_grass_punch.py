#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import re, hashlib
R=Path(__file__).resolve().parents[1]

# Old ARENA_Y=1 leftovers are gone from the three aligned gimmicks.
m5=(R/'data/graphics/map5/map.inc').read_text()
m6=(R/'data/graphics/map6/map.inc').read_text()
m10=(R/'data/graphics/map10/map.inc').read_text()
logic=(R/'logic.h').read_text(); render=(R/'render.h').read_text()
assert '#define SANDMAN_START_Y 8' in m5
assert '#define SEESAW_START_Y 10' in m6 and '#define SEESAW_START_Y 10' in m10
# pass364: positions are named macros (O(1) lookup); values unchanged.
for q in ('#define MAP5_SEESAW_X0 4','#define MAP5_SEESAW_X1 20','#define MAP5_SEESAW_Y0 4','#define MAP5_SEESAW_Y1 16'): assert q in logic
for q in ('4,5,','20,5,','4,17,','20,17,'): assert q not in logic

# CLIFF PUNCH still uses the exact original supplied tile strip.
g=R/'data/graphics/map15/grass_source.png'
assert hashlib.sha256(g.read_bytes()).hexdigest()=='0f92942e13a3016d35ffb32d50e514c59d362ec85adbdf59d6a1062d6cd3a52c'
assert Image.open(g).size==(16,656)
# Runtime generation keeps the exact common source and cliff tail ordering.
rg=(R/'tools/rebuild_graphics.py').read_text()
assert 'base = raw[:139]' in rg and 'special = raw[140:164] + raw[164:168]' in rg

# The checked-in runtime bank must still reproduce those source pixels exactly
# after the retired timer glyphs are stripped: 128 common tiles, 20 shared
# powerup tiles, then the six supplied cliff metatiles plus four black hole tiles.
def hx(path):
    return [int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]{2})',path.read_text())]
base=hx(R/'data/graphics/map15/tiles.inc')
spec=hx(R/'data/graphics/map15/specialtiles.inc')
assert len(base)==128*64 and len(spec)==28*64

def urgb(v):
    return (round((v&7)*255/7),round(((v>>3)&7)*255/7),round(((v>>6)&3)*255/3))
rev={urgb(v):v for v in range(256)}
im=Image.open(g).convert('RGB')
raw=[]
for ty in range(0,im.height,8):
    for tx in range(0,im.width,8):
        raw.append([rev[im.getpixel((tx+x,ty+y))] for y in range(8) for x in range(8)])
flat=lambda a:[v for t in a for v in t]
assert base==flat(raw[:128])
assert spec==flat(raw[140:164]+[[0]*64]*4)

# Punch is always visible; a hit no longer requires exact metatile alignment.
assert 'Map15PunchTouchesVictim' in logic and 'Map15VictimAtEdge' in logic
assert 'BotMapAligned(mb_pl[p].x,mb_pl[p].y)' not in logic.split('bool Map15TryPunch',1)[1].split('static void Map15FallTick',1)[0]
body=logic.split('bool Map15TryPunch',1)[1].split('static void Map15FallTick',1)[0]
assert 'mb_pl[p].anim=3;' in body and 'mb_pl[p].anim_timer=MAP15_PUNCH_FRAMES+MAP15_PUNCH_RECOVER_FRAMES;' in body
assert 'return true;' in body
assert 'dx>=1 && dx<=2' in logic and 'dy>= 1 && dy<= 2' in logic
assert 'Map15PitTile(GetMapTile' in logic
assert 'mb_pl[v].state=face;' in body and 'mb_pl[v].offset=0;' in body
assert 'if((mb_pl[p].state&MOVE) && mb_pl[p].offset)' in render
print('PASS: Sand Man and both seesaw stages are shifted up one 8x8 row; CLIFF PUNCH source is locked to the supplied strip and X always punches, with adjacent/8px-overlap edge knockoff')
