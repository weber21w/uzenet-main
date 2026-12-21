#!/usr/bin/env python3
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
vid=(ROOT/'video.c').read_text()
want=[0x00,0x49,0x4B,0x60,0x55,0x53,0xAD,0xFF,0x47,0x27,0x37,0x70,0xE9,0x9C,0x9F,0xB7]
m=re.search(r'displayPalette\[16\].*?=\s*\{(.*?)\};',vid,re.S)
assert m,'default SRAM palette initializer not found'
got=[int(x,16) for x in re.findall(r'0x[0-9A-Fa-f]{2}',m.group(1))]
assert got==want,(got,want)
assert '__attribute__((aligned(16)))' in vid,'SRAM palette is not 16-byte aligned'
print('PASS: corrected BBGGGRRR palette remains the default 16-color SRAM palette')
