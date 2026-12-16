#!/usr/bin/env python3
"""Export both verified raster phases and their average; not a display-flicker test."""
from pathlib import Path
from PIL import Image
import re
root=Path(__file__).resolve().parents[1];work=root/'build/emulator'
layout=(work/'layout.h').read_text()
width=int(re.search(r'#define WIDTH (\d+)',layout)[1]);height=int(re.search(r'#define HEIGHT (\d+)',layout)[1])
plane=width*height//8;size=plane*2;radar_x=width-24;radar_y=height-31
data=(work/'radar-state.bin').read_bytes();assert len(data)==size+height+186+4
buf=data[:size];grass=data[size:size+height];radar=data[size+height:size+height+186];palette=data[-4:]
def rgb(value):return ((value&7)*255//7,((value>>3)&7)*255//7,((value>>6)&3)*255//3)
sources=list(work.glob('console*.ppm'))+[work/'match.ppm']
base=Image.open(max(sources,key=lambda p:p.stat().st_mtime)).convert('RGB');frames=[]
for phase in range(2):
 im=base.copy()
 for y in range(height):
  for x in range(width):
   mask=128>>(x&7);at=y*(width//8)+x//8;pixel=bool(buf[at]&mask)+2*bool(buf[at+plane]&mask)
   if x>=radar_x and radar_y<=y<radar_y+30:
    rx=x-radar_x;ry=y-radar_y;at=ry*6+(rx//8)*2;ink=bool(radar[at]&mask)+2*bool(radar[at+1]&mask)
    if ink or ((rx+ry+phase)&1):pixel=ink
   colour=rgb(grass[y] if pixel==1 else palette[pixel])
   for dy in range(2):
    for dx in range(2):im.putpixel((x*2+dx,7+y*2+dy),colour)
 im=im.resize((width*4,(height*2+7)*2),Image.Resampling.NEAREST);im.save(work/f'radar-phase-{phase}.png');frames.append(im)
Image.blend(*frames,.5).save(work/'radar-average.png')
# GIF timing is quantized to hundredths of a second; phase PNGs are authoritative.
frames[0].save(work/'radar-phases.gif',save_all=True,append_images=[frames[1]],duration=20,loop=0)
print('Exported radar phase PNGs, time-average PNG, and approximate GIF preview')
