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
for ctx in range(16):
    for pawn in range(5):
        for style in range(3):
            image=Image.new('L',(16,16),WOOD);d=ImageDraw.Draw(image)
            d.rectangle((0,0,15,15),outline=EDGE);d.line((1,1,14,1),fill=LIGHT);d.line((1,2,1,14),fill=LIGHT)
            if ctx&1:d.line((0,0,15,0),fill=colors[1])
            if ctx&2:d.line((15,0,15,15),fill=colors[2])
            if ctx&4:d.line((0,15,15,15),fill=colors[3])
            if ctx&8:d.line((0,0,0,15),fill=colors[4])
            if pawn:
                d.ellipse((4,4,11,12),fill=EDGE);d.ellipse((4,3,11,11),fill=colors[pawn]);d.point((6,4),fill=WHITE)
                d.line((6,7,9,7),fill=WHITE if pawn!=4 else EDGE)
                if pawn in (1,3):d.line((7,5,7,9),fill=WHITE)
                if pawn==4:d.point((6,9),fill=EDGE);d.point((9,9),fill=EDGE)
            if style:d.rectangle((0,0,15,15),outline=WHITE if style==1 else GOLD)
            cells.extend(tile(image.crop((x,y,x+8,y+8)).tobytes()) for y in (0,8) for x in (0,8))
walls=[]
for style in range(4):
    for orientation in range(2):
        im=Image.new('L',(8,8),BG);d=ImageDraw.Draw(im);color=LIGHT if style==0 else WHITE if style==1 else GOLD if style==2 else RED
        d.rectangle((2,0,5,7) if orientation else (0,2,7,5),fill=color)
        if not style:d.line((5,0,5,7) if orientation else (0,5,7,5),fill=EDGE)
        walls.append(tile(im.tobytes()))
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
(ROOT/'graphics.h').write_text(array('tiles',b''.join(tiles))+array('cellTiles',cells)+array('wallTiles',walls)+array('glyphs',glyph)+array('menuFrame',menu)+f'#define BLANK_TILE {blank}\n#define BORDER_TILE {border}\n#define TILE_COUNT {len(tiles)}\n')
print(len(tiles),'tiles;',len(tiles)*64,'bytes; all pawn/goal/white-cursor/gold-hint combinations')
