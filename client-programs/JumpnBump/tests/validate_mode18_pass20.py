#!/usr/bin/env python3
from pathlib import Path
import re
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
INC=(ROOT/'data'/'mode18_sprites.inc').read_text()
MAKE=(ROOT/'default'/'Makefile').read_text()
MODE=(ROOT/'rcproam_spivram_mode.c').read_text()
JNB=(ROOT/'JumpnBump.c').read_text()

def arr(name):
    m=re.search(rf'\b{name}\s*\[[^]]*\]\s*PROGMEM\s*=\s*\{{(.*?)\}};',INC,re.S)
    if not m: raise SystemExit(f'PASS20 missing {name}')
    return [int(v,16) for v in re.findall(r'0x([0-9A-Fa-f]{2})',m.group(1))]

def rgb332(r,g,b): return ((b>>6)<<6)|((g>>5)<<3)|(r>>5)

mat=arr('jnb_m18_player_pixels')
mask=arr('jnb_m18_player_masks')
pal=arr('jnb_m18_material_palettes_flash')
assert len(mat)==9*256
assert len(mask)==9*32
assert len(pal)==64
assert max(mat)<=10

img=Image.open(ROOT/'data'/'resources'/'png'/'sprites.png').convert('RGBA')
for c in range(4):
    for f in range(9):
        for y in range(16):
            bits=(mask[(f*16+y)*2]<<8)|mask[(f*16+y)*2+1]
            for x in range(16):
                mid=mat[(f*16+y)*16+x]
                r,g,b,a=img.getpixel((x,(c*9+f)*16+y))
                v=rgb332(r,g,b)
                opaque=a>=128 and v not in (0xC7,0xCF)
                if bool(bits&(0x8000>>x)) != opaque:
                    raise SystemExit(('mask mismatch',c,f,x,y))
                got=pal[c*16+mid] if mid else 0
                want=v if opaque else 0
                if got!=want:
                    raise SystemExit(('pixel mismatch',c,f,x,y,got,want,mid))

assert 'M18_SPRITE_MATERIALS ?= 1' in MAKE
assert '-DM18_SPRITE_MATERIALS=$(M18_SPRITE_MATERIALS)' in MAKE
# Pass 22: palette lookups go through M18_PAL_READ (flash palettes).
assert 'if(s->palette) v=M18_PAL_READ(s->palette,v);' in MODE
assert 's->palette = &jnb_m18_material_palettes_flash[(u16)idx * 16u];' in JNB

old=36*256 + 36*32
new=len(mat)+len(mask)+len(pal)
print('Mode 18 Pass 20 shared-material rabbit sprites: PASS')
print(f'  exact 36-frame RGB332 reconstruction; material count={max(mat)}')
print(f'  sprite flash payload: {old} -> {new} bytes (save {old-new} bytes)')
