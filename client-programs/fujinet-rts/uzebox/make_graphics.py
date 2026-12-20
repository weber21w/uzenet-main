"""Build original Atari-derived 16x16 Mode 3 terrain and unit composites."""
import json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parent
assets=json.loads((ROOT.parent/'build/assets.json').read_text())
def pal(r,g,b):return round(r/255*7)|(round(g/255*7)<<3)|(round(b/255*3)<<6)
colors=[pal(0,145,36),pal(0,0,36),pal(180,145,0),pal(255,255,182)];RED=pal(255,73,85);WHITE=255;BG=pal(0,0,36);GOLD=pal(255,219,0)
tiles=[]
def tile(p):
    p=bytes(p)
    if p not in tiles:tiles.append(p)
    return tiles.index(p)
def map16(p):return [tile([p[y+j][x+i] for j in range(8) for i in range(8)]) for y in (0,8) for x in (0,8)]
def pixels(a,team=0):return [[RED if v==3 and team else colors[v] for v in row for _ in range(2)] for row in a]
blank=tile([BG]*64);ground=[]
for team in range(2):
    for t in assets['terrain']:ground+=map16(pixels(t,team))
units=[]
for context in (0,3):
    for team in range(2):
        for kind in range(12):
            p=[row[:] for row in assets['terrain'][4 if kind>=8 else context if kind<5 else 0]]
            for y in range(16):
                for x in range(8):
                    if assets['units'][kind*2][y][x]:p[y][x]=assets['units'][kind*2][y][x]
            units+=map16(pixels(p,team))
marks=[]
for badge in assets['building_badges']:
    for team in range(2):marks.append(tile([RED if v==3 and team else colors[v] for row in badge for v in row for _ in range(2)]))
src=Path('C:/uzebox-master/gfx/fonts/8x8/font-8x8.inc').read_text().split('PROGMEM={',1)[1];font=[int(n,16) for n in re.findall(r'0x([\da-fA-F]+)',src)]
glyph=[tile([WHITE if v else BG for v in font[(c-32)*64:(c-31)*64]]) for c in range(32,96)]
frame=[]
for k in range(6):
    p=[BG]*64
    for y in range(8):
        for x in range(8):
            if (k==0 and y==3) or (k==1 and x==3) or (k>=2 and ((y==3 and (x>=3 if k%2==0 else x<=3)) or (x==3 and (y>=3 if k<4 else y<=3)))):p[y*8+x]=GOLD
    frame.append(tile(p))
assert len(tiles)<=252,len(tiles)
def arr(name,data):return 'static const uint8_t '+name+'[] PROGMEM={'+','.join(map(str,data))+'};\n'
(ROOT/'graphics.h').write_text(arr('tiles',b''.join(tiles))+arr('groundTiles',ground)+arr('unitTiles',units)+arr('buildingMarks',marks)+arr('glyphs',glyph)+arr('menuFrame',frame)+f'#define BLANK_TILE {blank}\n#define TILE_COUNT {len(tiles)}\n')
print(len(tiles),'ROM tiles; 4 RAM tiles for a white cursor; no simulation on client')

