#!/usr/bin/env python3
"""Build the Battle Setup VRAM template plus the pre-expanded GUI font.

SETUP.DAT is loaded once by the dedicated title ROM into persistent SPI RAM.
Children therefore copy 8bpp font tiles directly into ram_tiles[] instead of
carrying a compact PROGMEM font and expanding it at runtime.
"""
from pathlib import Path
from PIL import Image
import argparse

W=30
H=22
RAM_TILES=36
BLANKT=0
MENUSTART=1
BLANK=RAM_TILES+BLANKT
FRAME=RAM_TILES+MENUSTART
FONT_GLYPHS=32
FONT_TILE_BYTES=64
FONT_BYTES=FONT_GLYPHS*FONT_TILE_BYTES

STATIC_TEXT=(
    (9,0,"BATTLE SETUP"),
    (8,4,"CPU LEVEL"),
    (8,6,"TEAM"),
    (8,8,"TIME"),
    (8,10,"ROUND"),
    (8,12,"GHOST"),
    (8,14,"BLOCK"),
    (8,16,"1P "),
    (8,17,"2P "),
    (8,18,"3P "),
    (8,19,"4P "),
)

def glyph(c: str) -> int:
    if '0' <= c <= '5':
        return ord(c)-ord('0')
    if 'A' <= c <= 'Z':
        return 6 + ord(c)-ord('A')
    raise ValueError(f'unsupported setup glyph {c!r}')

def put_text(v, x, y, s):
    for c in s:
        if x >= W:
            return
        v[y*W+x] = BLANK if c == ' ' else glyph(c)
        x += 1

def draw_menu(v,x,y,w,h):
    v[y*W+x]=FRAME+0
    v[y*W+x+w]=FRAME+1
    v[(y+h)*W+x]=FRAME+3
    v[(y+h)*W+x+w]=FRAME+2
    flop=True
    for xx in range(x+1,x+w):
        v[y*W+xx]=FRAME+5-int(flop)
        v[(y+h)*W+xx]=FRAME+4+int(flop)
        flop=not flop
    flop=True
    for yy in range(y+1,y+h):
        v[yy*W+x]=FRAME+7-int(flop)
        v[yy*W+x+w]=FRAME+6+int(flop)
        flop=not flop
    for yy in range(y+1,y+h):
        for xx in range(x+1,x+w):
            v[yy*W+xx]=BLANK

def build_setup():
    v=bytearray([BLANK])*(W*H)
    draw_menu(v,4,1,21,20)
    for x,y,s in STATIC_TEXT:
        put_text(v,x,y,s)
    assert len(v)==660
    return bytes(v)

def build_font(path: Path):
    im=Image.open(path).convert('RGB')
    if im.size != (16,128):
        raise SystemExit(f'{path}: expected 16x128 compact font source, got {im.size}')
    out=bytearray()
    for ti in range(FONT_GLYPHS):
        tx=(ti & 1)*8
        ty=(ti >> 1)*8
        for y in range(8):
            for x in range(8):
                rgb=im.getpixel((tx+x,ty+y))
                if rgb==(0,0,0): out.append(0x00)
                elif rgb==(255,255,255): out.append(0xff)
                else: raise SystemExit(f'{path}: font pixel {rgb} is not black/white')
    assert len(out)==FONT_BYTES
    return bytes(out)

def build(font_path: Path):
    return build_setup()+build_font(font_path)

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('out',type=Path)
    ap.add_argument('--font',type=Path,default=Path(__file__).resolve().parents[1]/'data/graphics/font.png')
    a=ap.parse_args()
    b=build(a.font)
    a.out.parent.mkdir(parents=True,exist_ok=True)
    a.out.write_bytes(b)
    print(f'Wrote {a.out} ({len(b)} bytes: 660-byte setup VRAM + {FONT_BYTES}-byte 8bpp font)')

if __name__=='__main__':
    main()
