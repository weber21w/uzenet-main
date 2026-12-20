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
    """Original Staunton-style pixel silhouettes, authored at their final size.

    A one-pixel boundary and integer detail strokes survive RGB332 output.
    No downsampling: the bishop slit, crown gaps and knight's face are actual
    pixels rather than subpixel marks that disappear when reduced.
    """
    mask = Image.new('L', (18, 24))
    d = ImageDraw.Draw(mask)
    details = []
    if kind == 1:  # Pawn: round head, distinct collar and tapered stem.
        d.polygon([(7,10),(10,10),(10,13),(12,16),(5,16),(7,13)], fill=255)
        d.ellipse((5,4,12,11), fill=255)
        details = [[(6,12),(11,12)]]
    elif kind == 2:  # Rook: deep two-pixel gaps between three square merlons.
        d.polygon([(3,3),(5,3),(5,6),(7,6),(7,3),(10,3),(10,6),
                   (12,6),(12,3),(14,3),(14,9),(12,11),(12,16),
                   (5,16),(5,11),(3,9)], fill=255)
        details = [[(4,9),(13,9)]]
    elif kind == 3:  # Knight: long muzzle, upright ear, curved mane and jaw.
        d.polygon([(5,16),(7,13),(8,11),(6,10),(3,11),(1,10),
                   (1,8),(5,5),(7,4),(8,1),(10,3),(12,4),
                   (14,7),(15,11),(14,15),(12,16)], fill=255)
        details = [[(7,6),(8,6)], [(2,9),(4,9)],
                   [(11,6),(12,8),(12,12),(11,14)]]
    elif kind == 4:  # Bishop: tall pointed mitre, with an open diagonal slit.
        d.polygon([(8,3),(9,3),(12,6),(13,9),(12,11),(10,12),
                   (10,14),(12,16),(5,16),(7,14),(7,12),(5,11),
                   (4,9),(5,6)], fill=255)
        d.rectangle((8,1,9,2), fill=255)
        # Negative space makes the cut legible on either square color.
        d.line([(11,5),(8,8)], fill=0, width=1)
        details = [[(6,12),(11,12)]]
    elif kind == 5:  # Queen: three separate jewels and a broad flared crown.
        d.polygon([(2,5),(6,10),(8,4),(9,4),(11,10),(15,5),
                   (13,13),(11,14),(10,15),(12,16),(5,16),
                   (7,15),(6,14),(4,13)], fill=255)
        for box in ((1,3,3,5),(7,1,10,4),(14,3,16,5)):
            d.rectangle(box, fill=255)
        details = [[(5,12),(12,12)], [(6,14),(11,14)]]
    elif kind == 6:  # King: a wide cross above a rounded, closed crown.
        d.polygon([(7,1),(10,1),(10,3),(12,3),(12,5),(10,5),
                   (10,8),(7,8),(7,5),(5,5),(5,3),(7,3)], fill=255)
        d.polygon([(5,8),(12,8),(14,10),(13,12),(10,13),
                   (10,14),(12,16),(5,16),(7,14),(7,13),
                   (4,12),(3,10)], fill=255)
        details = [[(5,12),(12,12)]]
    if kind:
        # Identical bottom eight rows share tiles across all six pieces.
        d.rectangle((5,16,12,18), fill=255)
        d.polygon([(5,18),(12,18),(14,20),(14,22),(3,22),(3,20)], fill=255)
        details += [[(5,18),(12,18)], [(4,20),(13,20)]]
    fill, edge = rgb(INK if black else WHITE), rgb(DETAIL if black else INK)
    result = Image.new('RGBA', mask.size)
    for y in range(24):
        for x in range(18):
            if mask.getpixel((x,y)):
                boundary = any(not (0 <= nx < 18 and 0 <= ny < 24)
                               or not mask.getpixel((nx,ny))
                               for nx,ny in ((x-1,y),(x+1,y),(x,y-1),(x,y+1)))
                result.putpixel((x,y),(edge if boundary else fill)+(255,))
    ink = ImageDraw.Draw(result)
    for stroke in details:
        ink.line(stroke, fill=edge+(255,), width=1)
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
