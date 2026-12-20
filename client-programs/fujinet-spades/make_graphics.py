"""Original Mode 3 card frames, rank/suit tiles and two-peg score tracks."""
from pathlib import Path
import os,re
from PIL import Image,ImageDraw
ROOT=Path(__file__).resolve().parent;UZ=Path(os.environ.get('UZEBOX_ROOT','C:/uzebox-master'))
def pal(r,g,b):return round(r/255*7)|(round(g/255*7)<<3)|(round(b/255*3)<<6)
BG=pal(10,15,55);WHITE=255;GOLD=pal(255,219,85);RED=pal(255,36,85);BLUE=pal(36,145,255);WOOD=pal(145,109,55);INK=pal(0,0,0)
tiles=[]
def tile(data):
    data=bytes(data);assert len(data)==64
    if data not in tiles:tiles.append(data)
    return tiles.index(data)
blank=tile(bytes([BG]*64));white=tile(bytes([WHITE]*64));back=tile(bytes(pal(36,73,145) if (x+y)%4 else GOLD for y in range(8) for x in range(8)))
fontsrc=(UZ/'gfx/fonts/8x8/font-8x8.inc').read_text().split('PROGMEM={',1)[1];font=[int(n,16) for n in re.findall(r'0x([0-9a-fA-F]+)',fontsrc)]
glyph=[]
for ch in range(32,96):glyph.append(tile(bytes(WHITE if p else BG for p in font[(ch-32)*64:(ch-31)*64])))
ranks=[]
for color in (INK,RED):
    for ch in 'A23456789TJQK':ranks.append(tile(bytes(color if p else WHITE for p in font[(ord(ch)-32)*64:(ord(ch)-31)*64])))
suits=[]
for suit in range(4):
    im=Image.new('L',(8,8),WHITE);d=ImageDraw.Draw(im);color=RED if suit in (1,2) else INK
    if suit==0:
        for box in ((2,0,5,3),(0,2,3,5),(4,2,7,5)):d.ellipse(box,fill=color)
        d.rectangle((3,4,4,7),fill=color)
    elif suit==1:d.polygon([(3,0),(7,3),(3,7),(0,3)],fill=color)
    elif suit==2:d.polygon([(0,1),(2,0),(3,2),(5,0),(7,1),(7,3),(3,7),(0,3)],fill=color)
    else:d.polygon([(3,0),(7,4),(5,6),(4,5),(4,7),(2,7),(2,5),(0,6),(0,4)],fill=color)
    suits.append(tile(im.tobytes()))
cards=[]
for style in range(4):
    im=Image.new('L',(24,32),WHITE);d=ImageDraw.Draw(im);d.rectangle((0,0,23,31),outline=pal(73,73,85) if style==0 else WHITE if style==1 else GOLD if style==2 else pal(36,255,255))
    cards.extend(tile(im.crop((x,y,x+8,y+8)).tobytes()) for y in range(0,32,8) for x in range(0,24,8))
pegs=[]
for style in range(5):
    im=Image.new('L',(8,8),WOOD);d=ImageDraw.Draw(im);d.ellipse((2,2,5,5),fill=INK,outline=GOLD)
    if style:
        color=RED if style<3 else BLUE;d.ellipse((1,1,6,6),fill=color if style in (1,3) else WOOD,outline=color);d.point((3,2),fill=WHITE)
    pegs.append(tile(im.tobytes()))
menu=[]
for kind in range(6):
    im=Image.new('L',(8,8),BG);d=ImageDraw.Draw(im)
    if kind==0:d.line((0,3,7,3),fill=GOLD)
    elif kind==1:d.line((3,0,3,7),fill=GOLD)
    else:
        d.line([(3,7),(3,5),(5,3),(7,3)],fill=GOLD)
        if kind in (3,5):im=im.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        if kind in (4,5):im=im.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    menu.append(tile(im.tobytes()))
assert len(tiles)<=256,len(tiles)
def array(name,data):return 'static const uint8_t '+name+'[] ROM={'+','.join(map(str,data))+'};\n'
(ROOT/'graphics.h').write_text(array('tiles',b''.join(tiles))+array('glyphs',glyph)+array('rankTiles',ranks)+array('suitTiles',suits)+array('cardTiles',cards)+array('pegTiles',pegs)+array('menuFrame',menu)+f'#define BLANK_TILE {blank}\n#define WHITE_TILE {white}\n#define CARD_BACK {back}\n#define TILE_COUNT {len(tiles)}\n')
print(len(tiles),'tiles;',len(tiles)*64,'bytes')
