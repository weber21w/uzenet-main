#!/usr/bin/env python3
"""Development fallback used only where the Java gconvert binary is unavailable.
It emits the same 8bpp BBGGGRRR byte arrays consumed by pack_sd_data.py.
Release/default Makefile builds use gconvert, not this script.
"""
from pathlib import Path
from PIL import Image
import sys

USER_TILES = 15


def enc(r,g,b): return (b & 0xc0) | ((g & 0xe0) >> 2) | ((r & 0xe0) >> 5)

def main():
    root=Path(__file__).resolve().parents[1]
    for theme in range(7):
        p=root/'data'/'sd'/f'bg{theme}_tiles.png'
        im=Image.open(p).convert('RGB')
        if im.size != (USER_TILES*8,8): raise SystemExit(f'{p}: bad size {im.size}')
        vals=[]
        # Gconvert tiles are tile-major, each tile row-major.
        for tile in range(USER_TILES):
            for y in range(8):
                for x in range(8): vals.append(enc(*im.getpixel((tile*8+x,y))))
        out=root/'data'/'sd'/f'bg{theme}_tiles.inc'
        with out.open('w') as f:
            f.write('#include <avr/pgmspace.h>\n')
            f.write(f'const char ax_bg{theme}_tiles[] PROGMEM = {{\n')
            for i in range(0,len(vals),16):
                f.write('  '+','.join(f'0x{v:02x}' for v in vals[i:i+16])+',\n')
            f.write('};\n')
    print('wrote local gconvert-compatible .inc files')
if __name__=='__main__': main()

