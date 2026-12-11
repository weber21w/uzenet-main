"""Generate a complete Mode 3 atlas, shared geometry, and reference board."""
from pathlib import Path
import re,os
from PIL import Image,ImageDraw
ROOT=Path(__file__).resolve().parent
UZ=Path(os.environ.get('UZEBOX_ROOT','C:/uzebox-master'))
coords=[]
for r in range(-8,9):
    lo,hi=(-r-4,4) if r<-4 else (-4,4-r) if r<=0 else (-4-r,4) if r<=4 else (-4,4-r)
    coords.extend((q,r) for q in range(lo,hi+1))
def camp(q,r):return 1 if r>4 else 2 if q+r>4 else 3 if q>4 else 4 if r<-4 else 5 if q+r<-4 else 6 if q<-4 else 0
def xy(q,r):return 108+8*(2*q+r),20+8*((3*(r+8))//2)
def pal(r,g,b):return round(r/255*7)|(round(g/255*7)<<3)|(round(b/255*3)<<6)
BG=pal(15,24,35);WOOD=pal(180,150,100);EDGE=pal(95,72,45);GRID=pal(130,108,72);HOLE=pal(45,35,25);WHITE=255;GOLD=pal(255,220,85)
colors=[WOOD]+[pal(*c) for c in [(36,109,255),(36,219,85),(255,219,0),(255,73,85),(0,219,255),(182,73,255)]]
im=Image.new('L',(256,224),BG);d=ImageDraw.Draw(im)
outline=[(108,16),(140,64),(204,64),(172,112),(204,160),(140,160),(108,216),(76,160),(12,160),(44,112),(12,64),(76,64)]
d.polygon(outline,fill=WOOD);d.line(outline+[outline[0]],fill=EDGE,width=5)
for q,r in coords:
    for dq,dr in ((1,0),(0,1),(-1,1)):
        if (q+dq,r+dr) in coords:d.line([xy(q,r),xy(q+dq,r+dr)],fill=GRID)
# Tile-aligned sockets allow all six marble colors on every hole with one atlas.
for q,r in coords:
    x,y=xy(q,r);d.rectangle((x-4,y-4,x+3,y+3),fill=WOOD)
tiles=[]
def tile(data):
    data=bytes(data)
    if data not in tiles:tiles.append(data)
    return tiles.index(data)
blank=tile(bytes([BG]*64));board=[]
for y in range(0,224,8):
    for x in range(0,256,8):board.append(tile(im.crop((x,y,x+8,y+8)).tobytes()))
nodes=[]
for style in range(4):
    row=[]
    for p in range(7):
        cell=Image.new('L',(8,8),WOOD);c=ImageDraw.Draw(cell)
        c.ellipse((1,1,6,6),fill=EDGE);c.ellipse((2,2,5,5),fill=HOLE)
        if p:
            c.ellipse((0,0,7,7),fill=HOLE);c.ellipse((1,0,6,6),fill=colors[p]);c.point((2,1),fill=WHITE)
            marks={1:[(3,3),(3,4)],2:[(2,3),(3,3),(4,3)],3:[(3,3)],4:[(3,2),(2,3),(3,3),(4,3),(3,4)],5:[(2,4),(3,3),(4,2)],6:[(2,2),(4,2),(3,3),(2,4),(4,4)]}
            for pt in marks[p]:c.point(pt,fill=WHITE if p!=3 else HOLE)
        if style:c.rectangle((0,0,7,7),outline=WHITE if style==1 else GOLD)
        if style==3:c.point((0,0),fill=WHITE);c.point((7,7),fill=WHITE)
        row.append(tile(cell.tobytes()))
    nodes.extend(row)
fontsrc=(UZ/'gfx/fonts/8x8/font-8x8.inc').read_text().split('PROGMEM={',1)[1]
font=[int(n,16) for n in re.findall(r'0x([0-9a-fA-F]+)',fontsrc)]
glyph=[]
for char in range(32,96):glyph.append(tile(bytes(WHITE if p else BG for p in font[(char-32)*64:(char-31)*64])))
border=tile(bytes(WHITE if x==3 else BG for y in range(8) for x in range(8)))
menu=[]
for kind in range(6):
    cell=Image.new('L',(8,8),BG);c=ImageDraw.Draw(cell)
    if kind==0:c.line((0,3,7,3),fill=GOLD);c.line((0,5,7,5),fill=EDGE)
    elif kind==1:c.line((3,0,3,7),fill=GOLD);c.line((5,0,5,7),fill=EDGE)
    else:
        # Rounded gold corner, mirrored for the four frame corners.
        c.line([(3,7),(3,5),(5,3),(7,3)],fill=GOLD);c.line([(5,7),(5,6),(6,5),(7,5)],fill=EDGE)
        if kind in (3,5):cell=cell.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        if kind in (4,5):cell=cell.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    menu.append(tile(cell.tobytes()))
assert all(len(t)==64 for t in tiles)
assert len(tiles)<=256, len(tiles)
def array(name,values,typ='uint8_t'):return 'static const '+typ+' '+name+'[] ROM={'+','.join(map(str,values))+'};\n'
(ROOT/'graphics.h').write_text(array('tiles',b''.join(tiles))+array('boardMap',board)+array('nodeTiles',nodes)+array('glyphs',glyph)+array('menuFrame',menu)+array('holeX',[(xy(*p)[0]-4)//8 for p in coords])+array('holeY',[(xy(*p)[1]-4)//8 for p in coords])+f'#define BLANK_TILE {blank}\n#define BORDER_TILE {border}\n')
dirs=[(1,0),(0,1),(-1,1),(-1,0),(0,-1),(1,-1)]
(ROOT/'geometry.h').write_text(array('camps',[camp(*p) for p in coords])+array('neighbors',[coords.index((q+dq,r+dr)) if (q+dq,r+dr) in coords else 255 for q,r in coords for dq,dr in dirs])+array('axisQ',[q&255 for q,r in coords])+array('axisR',[r&255 for q,r in coords]))
print(f'{len(tiles)} flash tiles, {len(tiles)*64} bytes; all colors and cursor/highlight combinations included')
if __name__=='__main__':
    import json
    (ROOT/'server/geometry.json').write_text(json.dumps(coords))
