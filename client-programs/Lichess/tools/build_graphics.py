#!/usr/bin/env python3
"""Build original flat chess artwork as Uzebox mode-5 tiles (6x8, RGB332).

Only the generic bitmap font is retained from the earlier client. Piece shapes,
board, title and panels are generated here. Pillow is needed to regenerate;
checked-in includes keep ordinary AVR builds independent of image tools.
"""
from pathlib import Path
import argparse
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
TW, TH = 6, 8
SCALE = 4


def color(rgb):
    r, g, b = rgb
    return round(r * 7 / 255) | round(g * 7 / 255) << 3 | round(b * 3 / 255) << 6


def rgb(value):
    return (value & 7) * 255 // 7, (value >> 3 & 7) * 255 // 7, (value >> 6) * 255 // 3


INK = color((0, 0, 0))
LIGHT = color((176, 158, 190))
DARK = color((110, 93, 136))
WHITE = color((224, 224, 240))
DETAIL = color((174, 174, 177))
ACCENT = color((177, 158, 96))
SELECT = color((131, 143, 75))
FONT = Image.open(ROOT / 'resources/Font6x8.bmp').convert('L')


def solid(value):
    return bytes([value] * (TW * TH))


def glyph(character, foreground=WHITE):
    n = ord(character) - 32
    source = FONT.crop(((n % 16) * TW, (n // 16) * TH, (n % 16 + 1) * TW, (n // 16 + 1) * TH))
    return bytes(foreground if p else INK for p in source.getdata())


def piece(kind, black=False):
    """Simple outlined silhouettes, authored on an 18x24 logical grid."""
    image = Image.new('RGBA', (18 * SCALE, 24 * SCALE))
    d = ImageDraw.Draw(image)
    fill = rgb(INK if black else WHITE) + (255,)
    edge = rgb(DETAIL if black else INK) + (255,)
    def box(coords): return tuple(round(v * SCALE) for v in coords)
    def poly(points):
        points = [(round(x * SCALE), round(y * SCALE)) for x, y in points]
        d.polygon(points, fill=fill)
        d.line(points + [points[0]], fill=edge, width=SCALE, joint='curve')
    def ellipse(coords): d.ellipse(box(coords), fill=fill, outline=edge, width=SCALE)
    def line(points, width=.7):
        d.line([(round(x * SCALE), round(y * SCALE)) for x, y in points], fill=edge, width=max(1, round(width * SCALE)))
    # Shared pedestal keeps silhouettes steady and conserves flash tiles.
    if kind == 1:  # Pawn
        poly([(7,9),(11,9),(10.5,12),(12.5,18),(5.5,18),(7.5,12)])
        ellipse((5.8,3.5,12.2,10))
    elif kind == 2:  # Rook: three crenellations and a straight tower.
        poly([(3.5,3),(6,3),(6,6),(8,6),(8,3),(10,3),(10,6),(12,6),(12,3),
              (14.5,3),(14,9),(12,10),(12,17),(14,19),(4,19),(6,17),(6,10),(4,9)])
        line([(5,10),(13,10)]); line([(6,16.5),(12,16.5)])
    elif kind == 3:  # Knight: ear, muzzle, eye and mane.
        poly([(4,19),(5,16),(7,12),(5.5,11),(3,12),(2,9.5),(5.5,6),(7,5),
              (8,2),(10,5),(12.5,7),(14,12),(13,17),(15,19)])
        line([(10,7),(11.5,10),(11,15)])
        d.ellipse(box((6.5,7.5,7.5,8.5)), fill=edge)
        line([(3,10),(5.5,9.5)], .5)
    elif kind == 4:  # Bishop: pointed mitre with a diagonal cut.
        poly([(7,12),(11,12),(10.5,16),(14,19),(4,19),(7.5,16)])
        ellipse((5,5,13,13))
        poly([(6,8),(9,3),(12,8)])
        line([(10,5.5),(7.5,10)], .9)
        ellipse((8,1.5,10,3.5))
    elif kind == 5:  # Queen: three crown points and a broad crown band.
        poly([(3,5),(6,10),(9,3),(12,10),(15,5),(12.5,15),(11,17),(14,19),
              (4,19),(7,17),(5.5,15)])
        line([(5.5,13.5),(12.5,13.5)])
        for x,y in ((3,4),(9,2),(15,4)): ellipse((x-1,y-1,x+1,y+1))
    elif kind == 6:  # King: cross above a rounded crown.
        poly([(7,11),(11,11),(10.5,16),(14,19),(4,19),(7.5,16)])
        ellipse((4,6.5,14,13))
        poly([(8,2),(10,2),(10,3.5),(12,3.5),(12,5.5),(10,5.5),(10,8),
              (8,8),(8,5.5),(6,5.5),(6,3.5),(8,3.5)])
        line([(6.5,12),(11.5,12)])
    if kind:
        poly([(5,18),(13,18),(14.5,20.5),(14.5,21.5),(3.5,21.5),(3.5,20.5)])
    # Keep a small deliberate palette; no photographic shading or texture.
    image = image.resize((18,24), Image.Resampling.LANCZOS)
    alpha = image.getchannel('A')
    result = Image.new('RGBA', image.size)
    for y in range(24):
        for x in range(18):
            if alpha.getpixel((x,y)) >= 128:
                p=image.getpixel((x,y))
                # Preserve outline/interior contrast without extra ramp colors.
                choices=(rgb(INK if black else WHITE), rgb(DETAIL if black else INK))
                c=min(choices,key=lambda c:sum((c[i]-p[i])**2 for i in range(3)))
                result.putpixel((x,y),c+(255,))
    return result


def flatten(image, background):
    out=Image.new('RGB',image.size,rgb(background));out.paste(image,mask=image.getchannel('A'))
    return out


def tile(image, x, y):
    return bytes(color(p) for p in image.crop((x,y,x+TW,y+TH)).convert('RGB').getdata())


def table(name, values):
    lines=[f'const char {name}[] PROGMEM = {{']
    for i in range(0,len(values),TW):
        lines.append('    '+','.join(f'0x{v:02X}' for v in values[i:i+TW])+',')
    return '\n'.join(lines+['};',''])


def tilemap(name, width, height, values):
    assert len(values)==width*height
    lines=[f'const char {name}[2 + {width} * {height}] PROGMEM = {{',f'    {width},{height},']
    for y in range(height): lines.append('    '+','.join(map(str,values[y*width:(y+1)*width]))+',')
    return '\n'.join(lines+['};',''])


def generate(preview=None):
    game={0:solid(INK),171:solid(LIGHT),172:solid(DARK),173:solid(SELECT)}
    known={v:k for k,v in game.items()}
    def add(data):
        if data not in known:
            number=next((n for n in range(1,171) if n not in game), None)
            if number is None:
                raise ValueError('Piece artwork exceeds the 170-tile graphics budget')
            known[data]=number;game[number]=data
        return known[data]
    maps=[]
    for black in (False,True):
        sides=[]
        for background in (LIGHT,DARK):
            kinds=[]
            for kind in range(7):
                image=flatten(piece(kind,black),background)
                kinds.append([3,3]+[add(tile(image,x,y)) for y in range(0,24,TH) for x in range(0,18,TW)])
            sides.append(kinds)
        maps.append(sides)
    used=len(game)-4
    for n in range(228): game.setdefault(n,solid(INK))
    for n,c in enumerate('0123456789ABCDEFGH'):game[174+n]=glyph(c)
    for n,c in enumerate('QNRB+'):game[192+n]=glyph(c,ACCENT)
    for n,c in enumerate('MO'):game[198+n]=glyph(c)
    for n,c in enumerate('ABCDEFGHIJKLMNOPQRSTUVWXYZ'):game[201+n]=glyph(c)
    game[227]=glyph('<',ACCENT)
    game[197]=glyph('-')
    game[200]=glyph(':')
    board=[0]*(40*28)
    for y in range(24):
        for x in range(24):board[(y+2)*40+x+3]=171 if (x//3+y//3)%2==0 else 172
    promotion=[172 if y in (0,4) or x in (0,13) else 171 for y in range(5) for x in range(14)]
    # A new title icon uses the same language as the new board pieces.
    menu_image=Image.new('RGB',(240,224),rgb(INK))
    d=ImageDraw.Draw(menu_image)
    for y in range(2):
        for x in range(2):d.rectangle((18+x*36,40+y*48,53+x*36,87+y*48),fill=rgb(LIGHT if (x+y)%2==0 else DARK))
    hero=piece(6).resize((54,72),Image.Resampling.NEAREST)
    menu_image.paste(hero,(27,52),hero)
    menu={n:glyph(chr(n-108+32)) for n in range(108,204)}
    menu_known={solid(INK):108}
    menu_map=[]
    for y in range(0,224,TH):
        for x in range(0,240,TW):
            data=tile(menu_image,x,y)
            if data not in menu_known:
                index=next(n for n in range(108) if n not in menu)
                menu_known[data]=index;menu[index]=data
            menu_map.append(menu_known[data])
    for n in range(204):menu.setdefault(n,solid(INK))
    for x,c in enumerate('LICHESS'):menu_map[9*40+22+x]=108+ord(c)-32
    for x,c in enumerate('UZENET CHESS'):menu_map[12*40+20+x]=108+ord(c)-32
    graphics='// Generated by tools/build_graphics.py. Original flat artwork; generic 6x8 font.\n'
    graphics+=table('menu',b''.join(menu[n] for n in range(204)))
    graphics+=tilemap('menu_screen',40,28,menu_map)
    graphics+=table('game',b''.join(game[n] for n in range(228)))
    graphics+=tilemap('game_board',40,28,board)
    graphics+=tilemap('game_promotion',14,5,promotion)
    (ROOT/'graphics.inc').write_text(graphics)
    layout=['// Generated by tools/build_graphics.py. [piece color][square color][piece type].',
            'const char pieces_map[2][2][7][11] PROGMEM = {']
    for sides in maps:
        layout.append('    {')
        for kinds in sides:
            layout.append('        {')
            layout.extend('            {'+','.join(map(str,m))+'},' for m in kinds)
            layout.append('        },')
        layout.append('    },')
    layout.extend(['};',''])
    (ROOT/'piece_maps.inc').write_text('\n'.join(layout))
    if preview:
        canvas=Image.new('RGB',(240,224),rgb(INK))
        for rank in range(8):
            for file in range(8):
                background=LIGHT if (rank+file)%2==0 else DARK
                kind=([2,3,4,5,6,4,3,2][file] if rank in (0,7) else 1 if rank in (1,6) else 0)
                canvas.paste(flatten(piece(kind,rank<2),background),(18+file*18,16+rank*24))
        canvas.resize((640,448),Image.Resampling.NEAREST).save(preview)
    print(f'Generated 228 game tiles ({used} piece tiles), 204 menu tiles; no board coordinates')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--preview',type=Path)
    args=parser.parse_args();generate(args.preview)
