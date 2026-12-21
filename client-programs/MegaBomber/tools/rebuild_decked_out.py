#!/usr/bin/env python3
"""Regenerate MAP21 DECKED OUT from the retained 16x512 BBGGGRRR strip.

Source layout is deliberately compact:
  metatile 0      floor
  metatiles 1..4  four animated hardblock frames
  remaining data  normal fire/bomb/digit sequence, shifted three metatiles
                  earlier because DECKED OUT has no softblock dissolve bank.
"""
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data/graphics/map21'
SRC=D/'leveltiles.png'

def uzebox_rgb(v):
    r=v&7; g=(v>>3)&7; b=(v>>6)&3
    return (round(r*255/7),round(g*255/7),round(b*255/3))
EXACT={uzebox_rgb(v):v for v in range(256)}

def read_tiles(path):
    im=Image.open(path).convert('RGBA')
    if im.size!=(16,512):
        raise SystemExit(f'{path}: expected 16x512, got {im.size}')
    pix=[]
    for r,g,b,a in im.getdata():
        if a==0: pix.append(0xFE)
        else:
            try: pix.append(EXACT[(r,g,b)])
            except KeyError: raise SystemExit(f'{path}: non-BBGGGRRR color {(r,g,b)}')
    tiles=[]
    for ti in range(128):
        tx=(ti&1)*8; ty=(ti>>1)*8
        tile=[]
        for y in range(8):
            off=(ty+y)*16+tx
            tile.extend(pix[off:off+8])
        tiles.append(tile)
    return tiles

def frag(tiles,first=0):
    out=[]
    for i,t in enumerate(tiles):
        out += [f'/* tile {i+first} */','']
        for y in range(8):
            out.append('  '+','.join(f'0x{v:02X}' for v in t[y*8:(y+1)*8])+',')
        out.append('')
    return '\n'.join(out)

t=read_tiles(SRC)
floor=t[0:4]
hard=t[4:20]          # source metatiles 1..4
fire=t[20:104]         # 84 tiles / 21 metatiles
bomb=t[104:116]        # 12 tiles / 3 metatiles
digits=t[116:127]      # 11 8x8 digits/status glyphs
assert [len(x) for x in (floor,hard,fire,bomb,digits)]==[4,16,84,12,11]

(D/'specialtiles.inc').write_text(
    '/* Generated from leveltiles.png: four animated hardblock frames. */\n'+frag(hard))
(D/'specialsprites.inc').write_text('/* MAP21 has no level-specific sprite bank. */\n')
(D/'foreground.inc').write_text('/* MAP21 has no foreground mask bank. */\n')
black=[[0]*64]
(D/'tiles.inc').write_text('\n'.join([
    '/* Generated from leveltiles.png by tools/rebuild_decked_out.py */',
    'const char MapTiles[] PROGMEM ={',
    frag(floor),
    frag(fire,4),
    frag(bomb,88),
    frag(digits,100),
    '#include "../powerups.inc"',
    '#include "specialtiles.inc"',
    '/* Shared all-black status-row tile. */',
    frag(black),
    '', '};', ''
]))
print('Generated MAP21 DECKED OUT graphics')
