"""Original Mode 3 army rank badges, selection borders and menu frame."""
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
blank=tile(bytes([BG]*64));pieces=[];grounds=[]
fontsrc=(UZ/'gfx/fonts/8x8/font-8x8.inc').read_text().split('PROGMEM={',1)[1];font=[int(n,16) for n in re.findall(r'0x([0-9a-fA-F]+)',fontsrc)]

labels='123456789MBF?'
patterns=['00100/01100/00100/00100/00100/00100/01110','01110/10001/00001/00010/00100/01000/11111','11110/00001/00001/01110/00001/00001/11110','00010/00110/01010/10010/11111/00010/00010','11111/10000/10000/11110/00001/00001/11110','01110/10000/10000/11110/10001/10001/01110','11111/00001/00010/00100/01000/01000/01000','01110/10001/10001/01110/10001/10001/01110','01110/10001/10001/01111/00001/00001/01110','10001/11011/10101/10101/10001/10001/10001','11110/10001/10001/11110/10001/10001/11110','11111/10000/10000/11110/10000/10000/10000','01110/10001/00001/00010/00100/00000/00100']
for owner in range(2):
    color=pal(182,36,55) if not owner else pal(36,73,182)
    for ch in labels:
        for style in range(4):
            im=Image.new('L',(16,16),color);d=ImageDraw.Draw(im);d.rectangle((0,0,15,15),outline=pal(10,15,25));d.rectangle((3,3,6,6),outline=pal(255,219,85))
            for y,row in enumerate(patterns[labels.index(ch)].split('/')):
                for x,pixel in enumerate(row):
                    if pixel=='1':im.putpixel((9+x,8+y),WHITE)
            if style:d.rectangle((0,0,15,15),outline=WHITE if style==1 else GOLD if style==2 else pal(36,255,255))
            pieces.extend(tile(im.crop((x,y,x+8,y+8)).tobytes()) for y in (0,8) for x in (0,8))
for terrain in range(3):
    for style in range(4):
        im=Image.new('L',(16,16),pal(36,85,55) if terrain==0 else pal(36,109,55) if terrain==1 else pal(36,109,182));d=ImageDraw.Draw(im);d.rectangle((0,0,15,15),outline=pal(10,36,25))
        if terrain==2:
            for y in (3,7,11):d.line((2,y,12,y),fill=pal(109,182,255))
        if style:d.rectangle((0,0,15,15),outline=WHITE if style==1 else GOLD if style==2 else pal(36,255,255))
        grounds.extend(tile(im.crop((x,y,x+8,y+8)).tobytes()) for y in (0,8) for x in (0,8))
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
(ROOT/'graphics.h').write_text(array('tiles',b''.join(tiles))+array('pieceTiles',pieces)+array('groundTiles',grounds)+array('glyphs',glyph)+array('menuFrame',menu)+f'#define BLANK_TILE {blank}\n#define BORDER_TILE {border}\n#define TILE_COUNT {len(tiles)}\n')
print(len(tiles),'tiles;',len(tiles)*64,'bytes; board, ghost, cursor and frame tiles')
