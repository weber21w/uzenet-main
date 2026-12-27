#!/usr/bin/env python3
"""Scale the original illustrated logo and pack its tiles for the title split.

Scaling happens on the host, using area coverage in the Uzebox's RGB332 colour
levels. There is no runtime scaler, extra RAM, or external runtime logo file.
The original PNG/tile sheet and map remain the editable source of the artwork.
"""
from pathlib import Path
import re
from rebuild_graphics import parse_gconvert_array

def scaled_logo(data):
    raw=bytes(parse_gconvert_array(data/'.gfx/title.gconvert.inc','TitleTiles')[:113*64])
    # The lower screen uses the gameplay font's F6 paper colour. Match the
    # illustrated logo and blank tile to that colour instead of a white panel.
    raw=raw.replace(b'\xff',b'\xf6')
    template=(data/'title.template.inc').read_text()
    m=re.search(r'const char TitleMap\[\] PROGMEM\s*=\s*\{(.*?)\};',template,re.S)
    text=re.sub(r'//[^\n]*|/\*.*?\*/','',m[1],flags=re.S)
    values=[int(v,0) for v in re.findall(r'0[xX][0-9a-fA-F]+|\d+',text)]
    assert len(values)==2+values[0]*values[1]
    width,height=values[0]*8,values[1]*8
    assert (width,height)==(224,32)
    source=[raw[values[2+(y//8)*values[0]+x//8]*64+(y%8)*8+x%8]
            for y in range(height) for x in range(width)]
    # Exact 3/4 scale: each destination pixel covers a 4x4 area measured
    # in thirds of a source pixel. Integer weights total 16, with no dithering.
    small_width,small_height=width*3//4,height*3//4
    # An even tile width permits exact centring in the 32-tile screen.
    packed_width=(small_width+15)//16*16
    margin=(packed_width-small_width)//2
    pixels=bytearray([0xf6])*(packed_width*small_height)
    for y in range(small_height):
        for x in range(small_width):
            sums=[0,0,0]
            for sy in range(y*4//3,(y*4+3)//3+1):
                wy=min(y*4+4,(sy+1)*3)-max(y*4,sy*3)
                for sx in range(x*4//3,(x*4+3)//3+1):
                    wx=min(x*4+4,(sx+1)*3)-max(x*4,sx*3)
                    color=source[sy*width+sx];weight=wx*wy
                    sums[0]+=(color&7)*weight
                    sums[1]+=((color>>3)&7)*weight
                    sums[2]+=(color>>6)*weight
            r,g,b=((v+8)//16 for v in sums)
            pixels[y*packed_width+x+margin]=r|(g<<3)|(b<<6)
    return packed_width,small_height,bytes(pixels)


def compact_title(data):
    width,height,pixels=scaled_logo(data)
    tiles=[]; remap=[]
    for ty in range(0,height,8):
        for tx in range(0,width,8):
            tile=bytes(pixels[y*width+tx+x] for y in range(ty,ty+8) for x in range(8))
            if tile not in tiles: tiles.append(tile)
            remap.append(tiles.index(tile))
    blank=bytes([0xf6])*64
    if blank not in tiles: tiles.append(blank)
    output=(f'#define TITLEBLANK {tiles.index(blank)}\n'
            f'#define TITLE_MAP_WIDTH {width//8}\n'
            f'#define TITLE_MAP_Y {8-height//8-1}\n'
            'const char TitleTiles[] PROGMEM={\n')
    for tile in tiles:
        for at in range(0,64,8):output+=','.join(f'0x{v:02x}' for v in tile[at:at+8])+',\n'
    output+='};\nconst char TitleMap[] PROGMEM={'+','.join(map(str,[width//8,height//8]+remap))+'};\n'
    (data/'title.inc').write_text(output)
if __name__=='__main__':compact_title(Path(__file__).resolve().parents[1]/'data')
