"""Original Mode 3 board, goal strips, pawn composites and menu frame."""
from pathlib import Path
import re,os
from PIL import Image,ImageDraw
ROOT=Path(__file__).resolve().parent;UZ=Path(os.environ.get('UZEBOX_ROOT','C:/uzebox-master'))
def pal(r,g,b):return round(r/255*7)|(round(g/255*7)<<3)|(round(b/255*3)<<6)
BG=pal(10,15,55);WOOD=pal(180,145,90);LIGHT=pal(215,180,125);EDGE=pal(85,60,30);WHITE=255;GOLD=pal(255,220,85);RED=pal(255,36,85)
colors=[WOOD,pal(36,109,255),pal(36,219,85),pal(255,73,85),pal(255,219,0)]
tiles=[]
def tile(data):
    data=bytes(data);assert len(data)==64
    if data not in tiles:tiles.append(data)
    return tiles.index(data)
blank=tile(bytes([BG]*64));cells=[]
colors=[pal(36,36,55),pal(36,109,255),pal(255,219,0),pal(255,73,85),pal(36,219,85)]
for p in range(5):
    for style in range(4):
        im=Image.new('L',(8,8),colors[p]);d=ImageDraw.Draw(im)
        d.rectangle((0,0,7,7),outline=pal(10,15,25));d.line((1,1,6,1),fill=pal(85,85,85) if not p else colors[p])
        if p:d.point((2,2),fill=WHITE);d.point((5,5),fill=EDGE)
        if style:d.rectangle((0,0,7,7),outline=WHITE if style==1 else GOLD if style==2 else RED)
        cells.append(tile(im.tobytes()))
corners=[]
for p in range(1,5):
    im=Image.new('L',(8,8),colors[0]);d=ImageDraw.Draw(im);d.rectangle((0,0,7,7),outline=pal(10,15,25));d.rectangle((2,2,5,5),outline=colors[p]);corners.append(tile(im.tobytes()))
fontsrc=(UZ/'gfx/fonts/8x8/font-8x8.inc').read_text().split('PROGMEM={',1)[1];font=[int(n,16) for n in re.findall(r'0x([0-9a-fA-F]+)',fontsrc)]
glyph=[]
for ch in range(32,96):glyph.append(tile(bytes(WHITE if p else BG for p in font[(ch-32)*64:(ch-31)*64])))
border=tile(bytes(WHITE if x==3 else BG for y in range(8) for x in range(8)));menu=[]
for kind in range(6):
    im=Image.new('L',(8,8),BG);d=ImageDraw.Draw(im)
    if kind==0:d.line((0,3,7,3),fill=GOLD);d.line((0,5,7,5),fill=EDGE)
    elif kind==1:d.line((3,0,3,7),fill=GOLD);d.line((5,0,5,7),fill=EDGE)
    else:
        d.line([(3,7),(3,5),(5,3),(7,3)],fill=GOLD);d.line([(5,7),(5,6),(6,5),(7,5)],fill=EDGE)
        if kind in (3,5):im=im.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        if kind in (4,5):im=im.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    menu.append(tile(im.tobytes()))
assert len(tiles)<=256,len(tiles)
def array(name,data):return 'static const uint8_t '+name+'[] ROM={'+','.join(map(str,data))+'};\n'
(ROOT/'graphics.h').write_text(array('tiles',b''.join(tiles))+array('cellTiles',cells)+array('cornerTiles',corners)+array('glyphs',glyph)+array('menuFrame',menu)+f'#define BLANK_TILE {blank}\n#define BORDER_TILE {border}\n#define TILE_COUNT {len(tiles)}\n')
print(len(tiles),'tiles;',len(tiles)*64,'bytes; board, ghost, cursor and frame tiles')
