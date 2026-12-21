#!/usr/bin/env python3
"""Compare linked MegaBomber MIDI and 4-bit ADPCM ELFs."""
from pathlib import Path
import argparse
import re
import subprocess

LIMIT=61440

ap=argparse.ArgumentParser()
ap.add_argument('--map',type=int,default=0)
ap.add_argument('midi',type=Path)
ap.add_argument('adpcm4',type=Path)
a=ap.parse_args()

from avr_elf_size import avr_size  # GCC14-PORT: toolchain-neutral sizes

rows=[]
for name,path in [('MIDI',a.midi),('ADPCM4',a.adpcm4)]:
    p,d=avr_size(path)
    rows.append((name,p,d,LIMIT-p))
base=rows[0][1]

print(f'MegaBomber backend linked footprint - MAP{a.map}')
print('===========================================')
print('backend   program    free   data   vs MIDI')
for name,p,d,free in rows:
    delta=p-base
    print(f'{name:<8} {p:6d}  {free:6d}  {d:5d}  {delta:+7d}')
print()
for name,p,d,free in rows:
    status='fits' if free>=0 else f'OVER by {-free}'
    print(f'{name:<8}: {status} bytes relative to 60 KiB UZE program limit')
