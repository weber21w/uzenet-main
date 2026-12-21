#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import re
ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map14'

def rgb(v):
    return (round((v&7)*255/7),round(((v>>3)&7)*255/7),round(((v>>6)&3)*255/3))
exact={rgb(v) for v in range(256)}

def read_tiles(im):
    im=im.convert('RGB')
    out=[]
    for ty in range(0,im.height,8):
        for tx in range(0,im.width,8):
            out.append(im.crop((tx,ty,tx+8,ty+8)).tobytes())
    return out

# Stage wiring
inc=(ROOT/'data/graphics/mapincludes.inc').read_text()
mk=(ROOT/'default/Makefile').read_text()
gui=(ROOT/'gui.h').read_text()
prevh=(ROOT/'previewstream.h').read_text()
strings=(ROOT/'data/strings.inc').read_text()
assert '#elif MAP == 14' in inc and 'map14/tiles.inc' in inc and 'map14/map.inc' in inc
assert 'UZE_TARGET = $(MAP_PREFIX)$(MAP).UZE' in mk and 'PREV14.DAT' in mk and 'MAP=14 single' in mk
assert '#define PREVIEW_COUNT 18' in prevh
assert '(choice==0)?17:(choice-1)' in gui and '(choice==17)?0:(choice+1)' in gui
assert 'GRASS QUADRANT' in strings and 'levelNameOffset[18]' in strings
assert 'map14/grass_source.png' in mk

# Exact supplied source strip and generated compile sheet.
source=Image.open(D/'grass_source.png').convert('RGB')
level=Image.open(D/'leveltiles.png').convert('RGB')
assert source.size==(16,656), source.size
assert level.size==(16,672), level.size
assert set(source.getdata()) <= exact
assert set(level.getdata()) <= exact
src_tiles=read_tiles(source)
lvl_tiles=read_tiles(level)
assert len(src_tiles)==164 and len(lvl_tiles)==168
assert lvl_tiles[:164]==src_tiles
assert all(t==bytes(8*8*3) for t in lvl_tiles[164:168]), 'hole tiles must be all black'

# Canonical art ordering from the supplied strip.
# 0..3 grass, 4..27 six soft-boulder frames, 28..31 gray hard rock.
soft_metas=[b''.join(src_tiles[4+f*4:8+f*4]) for f in range(6)]
assert len(set(soft_metas))==6, 'all six soft-block dissolve frames must remain distinct'
assert src_tiles[28:32] != src_tiles[4:8], 'hard rock must be distinct from destructible boulder'
# Slot 139 is intentionally skipped; 140..163 are exactly six cliff metatiles.
special=(D/'specialtiles.inc').read_text()
assert special.count('/* tile ') == 28
assert '#define NUMSPECIALTILES 28' in (D/'defines.inc').read_text()
off=(D/'tileoffsets.inc').read_text()
for token in ('GRASS_CLIFF_TOP','GRASS_CLIFF_BOTTOM','GRASS_CLIFF_TL','GRASS_CLIFF_TR',
              'GRASS_CLIFF_BL','GRASS_CLIFF_BR','GRASS_HOLE'):
    assert token in off
assert '#define SPECIAL_SOLID_START SPECIAL_START' in off
assert '#define SPECIAL_SOLID_END SPECIAL_END' in off

# X-shaped permanent terrain map and four player starts.
maptxt=(D/'map.inc').read_text()
body=re.search(r'const char GameMaps\[\].*?\{(.*?)\};',maptxt,re.S).group(1)
toks=re.findall(r'\b(?:CLT|CRT|CLB|CRB|CT|CB|H|F|B|W|P)\b',body)
assert len(toks)==15*11, len(toks)
rows=[toks[i*15:(i+1)*15] for i in range(11)]
assert sum(t=='P' for t in toks)==4
assert rows[0][6:9]==['H','H','H'] and rows[1][6:9]==['H','H','H']
assert rows[4][0:4]==['CLT','CT','CT','CRT'] and rows[5][0:4]==['CLB','CB','CB','CRB']
assert rows[4][11:15]==['CLT','CT','CT','CRT'] and rows[5][11:15]==['CLB','CB','CB','CRB']
assert rows[9][6:9]==['CLT','CT','CRT'] and rows[10][6:9]==['CLB','CB','CRB']
# Movable gray rocks retain the staggered hard-block lattice outside permanent terrain.
assert sum(t=='W' for t in toks)>=12

logic=(ROOT/'logic.h').read_text()
for token in ('Map14RockDestinationOpen','Map14TryPushRock',
              'Map14TryPushRock(x,y-i,UP)','Map14TryPushRock(x,y+i,DOWN)',
              'Map14TryPushRock(x-i,y,LEFT)','Map14TryPushRock(x+i,y,RIGHT)'):
    assert token in logic, token
assert 'SetMapTile(x,y,FLOOR_START);' in logic and 'SetMapTile(nx,ny,WALL_START);' in logic
assert 'bomb_throw_mid[b]&UP' in logic and 'bomb_throw_mid[b]|=UP' in logic
assert 'map14_rock_push_mask' not in logic
assert 'player_x[p] < x+2' in logic and 'bomb_x[q] < x+2' in logic

prev=Image.open(ROOT/'data/previews/preview14.png').convert('RGB')
assert prev.size==(112,112)
assert set(prev.getdata()) <= exact
print('PASS: GRASS QUADRANT is wired as MAP14 / 15th selectable stage')
print('PASS: supplied 16x656 strip drives grass, six soft-block frames, gray hard rocks, fire/bombs and cliff art')
print('PASS: X-shaped permanent terrain = top hole + side cliffs + bottom cliff, all SPECIAL_SOLID')
print('PASS: gray hard rocks remain explosion-movable while permanent cliff/hole terrain cannot move')
