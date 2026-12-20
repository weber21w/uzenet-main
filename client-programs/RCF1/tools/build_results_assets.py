#!/usr/bin/env python3
"""Pack analysis artwork into the SD graphics bank; race cars stay in flash."""
from pathlib import Path
import re, runpy
R=Path(__file__).resolve().parents[1]
banner=runpy.run_path(str(R/'tools/build_banner_tiles.py'))
source=(R/'assets/car_sprites.c').read_text()
def array(name):
    s=source[source.index('const uint8_t '+name):]; s=s[s.index('={')+2:s.index('};')]
    return bytes(int(v,16) for v in re.findall(r'0x([0-9a-fA-F]{2})',s))
frames=array('rcproam_car_frame_pixels'); palettes=array('rcproam_car_palettes')
assert len(frames)==17*128 and len(palettes)==64
letters=''.join(sorted(set('RACE ANALYSIS TIME BEST PTS TOTAL')-{' '}))
chars=letters+'0123456789'; assert len(chars)==24
font=[]
for ch in chars:
    cols=banner['FONT5'][ord(ch)-65 if ch.isalpha() else 26+int(ch)]
    font.append(bytes(255 if x>=1 and x<6 and y<7 and cols[x-1]&(1<<y) else 0 for y in range(8) for x in range(8)))
ram=bytearray(b''.join(font))
# Side-facing 8x8 portraits: preserve the source silhouette and car colours.
raw=frames[:128]
pixels=[[((raw[y*8+x//2]>>(0 if x&1 else 4))&15) for x in range(16)] for y in range(16)]
for car in range(4):
    icon=[[palettes[car*16+pixels[x*2][y*2]] if pixels[x*2][y*2] else 0 for x in range(8)] for y in range(8)]
    ram+=bytes(icon[y][x] for y in range(8) for x in range(8))
ram+=bytes(128) # two RAM tiles updated for the scrolling checker seams
ram+=bytes(255 if (y==3 and 1<=x<=5) or (x==3 and 1<=y<=5) else 0 for y in range(8) for x in range(8))
ram+=bytes(255 if y==3 and 1<=x<=5 else 0 for y in range(8) for x in range(8))
assert len(ram)==32*64
def tile(ch):
    return 0 if ch==' ' else 128+chars.index(ch)
layout=bytearray(32*25)
def text(x,y,s): layout[y*32+x:y*32+x+len(s)]=bytes(map(tile,s))
text(7,1,'RACE ANALYSIS')
text(11,23,'  EST'); layout[23*32+11]=128+30
for car in range(4):
    top=3+5*car
    for y in range(top,top+4): layout[y*32+1:y*32+27]=bytes([2+car])*26
    layout[(top+1)*32+3]=128+24+car
    text(6,top,'TIME'); text(18,top,'BEST')
    text(6,top+1,'00 00 00'); text(18,top+1,'00 00 00')
    text(6,top+2,'PTS'); text(18,top+2,'TOTAL')
    layout[(top+3)*32+6]=128+30
    text(7,top+3,'00'); text(18,top+3,'00000'); text(3,top+2,str(car+1))
bank=bytearray(ram+layout); bank+=bytes((-len(bank))%512)
(R/'assets/results_bank.bin').write_bytes(bank)
(R/'assets/results_tiles.inc').write_text('0,255,3,16,128,146\n')
(R/'assets/results_assets.h').write_text('#pragma once\n#include <stdint.h>\n#include <avr/pgmspace.h>\n'+
    '#define RCP_RESULTS_SPI 0x8000UL\n'+f'#define RCP_RESULTS_SECTORS {len(bank)//512}u\n#define RCP_RESULTS_SUM16 {sum(bank)&65535}u\n'+
    f'#define RCP_RESULTS_ART_SPI {0x8000}UL\n#define RCP_RESULTS_LAYOUT_SPI {0x8000+len(ram)}UL\n'+
    f'#define RCP_RESULTS_DIGIT {len(letters)}u\n'+
    'extern const uint8_t rcp_results_tiles[6] PROGMEM;\n')
print(f'Results bank: {len(bank)} bytes; analysis art only; 32 RAM tiles; font {chars}')

runpy.run_path(str(R/'tools/build_menu_assets.py'))
