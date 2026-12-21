#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map10'

def tiles(im):
    out=[]
    for ty in range(0,im.height,8):
        for tx in range(0,im.width,8):
            out.append(im.crop((tx,ty,tx+8,ty+8)).tobytes())
    return out

level=Image.open(D/'leveltiles.png').convert('RGB')
source=Image.open(D/'clank_source.png').convert('RGB')
assert level.size==(16,576), level.size
assert source.size==(16,688), source.size
ls=tiles(level)
ssrc=tiles(source)
assert len(ls)==144 and len(ssrc)==172
# leveltiles.png itself is now in engine order. The original artist strip is
# retained separately in clank_source.png for reference/reconstruction.
assert ls[:28] == ssrc[:28]
assert ls[28:32] == ssrc[32:36]       # metal wall frame A -> WALL_START
assert ls[32:139] == ssrc[40:147]     # normal fire/bomb/number sequence
assert ls[139:143] == ssrc[36:40]     # metal wall frame B -> special bank
assert len(set(ls[143]))==1 and ls[143][:3]==bytes((0,0,0))

strings=(ROOT/'data'/'strings.inc').read_text()
assert 'CLANK CLANK' in strings
preview=(ROOT/'previewstream.h').read_text()
assert '#define PREVIEW_COUNT 22' in preview
mk=(ROOT/'default'/'Makefile').read_text()
assert 'UZE_TARGET = $(MAP_PREFIX)$(MAP).UZE' in mk and 'PREV11.DAT' in mk
text=(D/'tileoffsets.inc').read_text()
assert '#define NUM_SPECIAL_TILES 4' in text
assert 'CLANK_WALL_B_START' in text
assert 'CLANK_WALL_A_START' not in text
assert '#define SPECIAL_SOLID_START CLANK_WALL_B_START' in text
# Build script must consume MAP9 like an ordinary ordered level strip; no
# source-index repack is allowed anymore.
rebuild=(ROOT/'tools'/'rebuild_graphics.py').read_text()
assert 'base = raw[:28] + raw[32:36] + raw[40:147]' not in rebuild
assert 'special = raw[36:40]' not in rebuild
assert 'elif m == 10:' not in rebuild[rebuild.index('# Per-map graphics.'):]
# CLANK uses its own bottom-of-original-strip seesaw artwork, not MAP5's green seesaw.
ss=Image.open(D/'seesaw.png').convert('RGB')
assert ss.size==(48,32)
assert ss.tobytes()!=Image.open(ROOT/'data'/'graphics'/'map6'/'seesaw.png').convert('RGB').tobytes()
logic=(ROOT/'logic.h').read_text()
assert 'Map9AnimateWalls' in logic
assert 'u8 base=(frame&1)?CLANK_WALL_B_START:WALL_START;' in logic
assert 'Map5SeeSawBombArrive' in logic
assert 'Map5SeeSawCenterContains' in logic
assert '#define MAP5_SEESAW_COUNT 4' in logic
for coord in ('4,4,','20,4,','4,16,','20,16,'):
    assert coord in logic
assert 'ThrowBomb(opposite_x,sy,launch_dir,16,j);' in logic

mapinc=(D/'map.inc').read_text()
rows=[]
body=mapinc[mapinc.index('const char GameMaps[] PROGMEM = {'):]
for line in body.splitlines()[1:12]:
    rows.append([x.strip() for x in line.strip().rstrip(',').split(',')])
# Each corner spawn has a perpendicular escape turn: outer cell of rows 1/9 is floor.
assert rows[1][0]=='F' and rows[1][14]=='F'
assert rows[9][0]=='F' and rows[9][14]=='F'

# CLANK must now contain the complete conventional hard-block lattice: every
# odd map row / odd map column location is W, with no holes for seesaws.
for ry,row in enumerate(rows):
    for rx,v in enumerate(row):
        if (ry&1) and (rx&1):
            assert v=='W', (ry,rx,'missing hard block')
        elif v=='W':
            raise AssertionError((ry,rx,'off-grid hard block'))

im=Image.open(ROOT/'data'/'previews'/'preview10.png').convert('RGB')
assert im.size==(112,112)
mini=Image.open(D/'seesaw.png').convert('RGB').crop((0,0,48,16)).resize((24,16),Image.Resampling.NEAREST)
for tx,ty in ((1,1),(10,1),(1,7),(10,7)):
    assert im.crop((tx*8,ty*8,tx*8+24,ty*8+16)).tobytes()==mini.tobytes()

# The authored map must expose all four 3-cell seesaw footprints at rows 2/8.
for ry in (2,8):
    for x0 in (2,10):
        assert rows[ry][x0:x0+3]==['F','F','F'], (ry,x0,rows[ry][x0:x0+3])

print('PASS: MAP9 leveltiles.png is physically reordered into normal engine tile order')
print('PASS: MAP9 build no longer performs source-index repacking')
print('PASS: MAP9 uses its own supplied 48x32 seesaw artwork and seesaw logic')
print('PASS: all four CLANK CLANK starting corners have a self-escape turn after planting a bomb')
