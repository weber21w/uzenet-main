"""Original wood board and line-preserving checker composites for Mode 3."""
from pathlib import Path
import os,re
from PIL import Image,ImageDraw
ROOT=Path(__file__).resolve().parent;UZ=Path(os.environ.get('UZEBOX_ROOT','C:/uzebox-master'))
def pal(r,g,b):return round(r/255*7)|(round(g/255*7)<<3)|(round(b/255*3)<<6)
BG=pal(10,15,55);WOOD=pal(180,145,90);EDGE=pal(85,60,30);LIGHT=pal(215,180,125);WHITE=255;GOLD=pal(255,220,85);CYAN=pal(36,219,255)
tiles=[]
def tile(data):
    data=bytes(data);assert len(data)==64
    if data not in tiles:tiles.append(data)
    return tiles.index(data)
blank=tile(bytes([BG]*64));im=Image.new('L',(176,176),WOOD);d=ImageDraw.Draw(im)

points=[]
for inset in (8,32,56):
    lo,hi=inset,176-inset;mid=88
    points.extend([(lo,lo),(mid,lo),(hi,lo),(hi,mid),(hi,hi),(mid,hi),(lo,hi),(lo,mid)])
    d.rectangle((lo,lo,hi,hi),outline=EDGE,width=1)
for a,b in ((points[1],points[17]),(points[3],points[19]),(points[5],points[21]),(points[7],points[23])):d.line((a,b),fill=EDGE,width=1)
for x,y in points:d.ellipse((x-2,y-2,x+2,y+2),fill=EDGE);d.point((x,y),fill=LIGHT)
board=[tile(im.crop((x,y,x+8,y+8)).tobytes()) for y in range(0,176,8) for x in range(0,176,8)]
composites=[]
for x,y in points:
    for piece in range(3):
        for style in range(4):
            cell=im.crop((x-8,y-8,x+8,y+8));c=ImageDraw.Draw(cell)
            if piece:
                c.ellipse((2,3,14,15),fill=EDGE);c.ellipse((2,1,14,13),fill=WHITE if piece==1 else pal(36,73,170),outline=EDGE);c.arc((4,3,12,11),190,290,fill=LIGHT if piece==1 else CYAN)
            if style:c.rectangle((0,0,15,15),outline=WHITE if style==1 else GOLD if style==2 else CYAN)
            composites.extend(tile(cell.crop((a,b,a+8,b+8)).tobytes()) for b in (0,8) for a in (0,8))
fontsrc=(UZ/'gfx/fonts/8x8/font-8x8.inc').read_text().split('PROGMEM={',1)[1];font=[int(n,16) for n in re.findall(r'0x([0-9a-fA-F]+)',fontsrc)]
glyph=[tile(bytes(WHITE if p else BG for p in font[(ch-32)*64:(ch-31)*64])) for ch in range(32,96)]
menu=[]
for kind in range(6):
    cell=Image.new('L',(8,8),BG);c=ImageDraw.Draw(cell)
    if kind==0:c.line((0,3,7,3),fill=GOLD);c.line((0,5,7,5),fill=EDGE)
    elif kind==1:c.line((3,0,3,7),fill=GOLD);c.line((5,0,5,7),fill=EDGE)
    else:
        c.line([(3,7),(3,5),(5,3),(7,3)],fill=GOLD);c.line([(5,7),(5,6),(6,5),(7,5)],fill=EDGE)
        if kind in (3,5):cell=cell.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        if kind in (4,5):cell=cell.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    menu.append(tile(cell.tobytes()))
assert len(tiles)<=256,len(tiles)
def array(n,v):return 'static const uint8_t '+n+'[] ROM={'+','.join(map(str,v))+'};\n'
(ROOT/'graphics.h').write_text(array('tiles',b''.join(tiles))+array('boardTiles',board)+array('pointTiles',composites)+array('pointX',[(x-8)//8 for x,y in points])+array('pointY',[(y-8)//8 for x,y in points])+array('glyphs',glyph)+array('menuFrame',menu)+f'#define BLANK_TILE {blank}\n#define TILE_COUNT {len(tiles)}\n')
print(len(tiles),'tiles,',len(tiles)*64,'pixel bytes, every piece retains the underlying board lines')

