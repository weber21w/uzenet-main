#!/usr/bin/env python3
"""Derived artwork from the user-supplied NHL94 ROM. Sprite decoding follows
abdulahmad/NHL94SNES; see ATTRIBUTIONS.md for the original and C-port credits.
"""
from pathlib import Path
import struct,sys,json,argparse
import numpy as np
from PIL import Image
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'tools'));from export_assets import tile
p=argparse.ArgumentParser(description='Author native faceoff sprites from the user-provided ROM and palette capture. Normal builds use baked assets.');p.add_argument('--rom',type=Path,required=True);p.add_argument('--capture',type=Path,required=True);p.add_argument('--assets',type=Path,default=ROOT/'assets');args=p.parse_args();args.assets.mkdir(parents=True,exist_ok=True)
rom=args.rom.read_bytes();frames=[]
cgram=np.frombuffer(args.capture.read_bytes(),'<u2');colors=np.array([(int(v&31)*255//31,int(v>>5&31)*255//31,int(v>>10&31)*255//31) for v in cgram]);dac=np.array([(int(v&7)*255//7,int(v>>3&7)*255//7,int(v>>6)*255//3) for v in (args.assets/'palette.bin').read_bytes()]);maps=((colors[:,None,:]-dac[None,1:,:])**2).sum(axis=2).argmin(axis=1)+1;maps[144+14]=13
for f in range(423,433):
 v=0x828000+struct.unpack_from('<I',rom,0x10000+(f-1)*4)[0];a=((v>>16)&127)*32768+(v&32767);pieces,flags=rom[a:a+2];first,second,start=struct.unpack_from('<HHH',rom,a+12);gfx=rom[a+start:a+start+first+(second if flags&128 else 0)];p=np.zeros((80,96),np.uint8)
 for i in reversed(range(pieces)):
  x,y,attr,big=struct.unpack_from('<hhHB',rom,a+22+7*i);size=16 if big else 8;q=np.zeros((size,size),np.uint8)
  for ty in range(size//8):
   for tx in range(size//8):
    idx=(attr&511)+tx+ty*16;off=idx*32;split=((first//2&0xff00)|0x100)*2
    if flags&128 and off>=split:off=first+off-split
    q[ty*8:ty*8+8,tx*8:tx*8+8]=tile(gfx[off:off+32])
  if attr&0x4000:q=q[:,::-1]
  if attr&0x8000:q=q[::-1]
  if f>=429:q=np.where(q,maps[128+((attr>>9)&7)*16+q],0).astype(np.uint8)
  x+=48;y+=72;dst=p[y:y+size,x:x+size];dst[q!=0]=q[q!=0]
 # Same native-grid cleanup priorities as treatment A, evaluated in each 2x2.
 result=np.zeros((40,48),np.uint8)
 for y in range(40):
  for x in range(48):
   h=np.bincount(p[2*y:2*y+2,2*x:2*x+2].ravel(),minlength=16)
   if f>=429:c=max(range(16),key=lambda c:(int(h[c])+(0.25 if c in [13,1,2] else 0),-c))
   elif h[14]:c=14
   elif h[7] and h[7]>=max(h[2],h[4],h[8]):c=7
   else:c=max(range(16),key=lambda c:(int(h[c])+(0.25 if c in [6,10,4,8,2] else 0),-c))
   result[y,x]=c
 frames.append(result)
# The original referee torso/legs live in the static BG1 faceoff map,
# separately from his animated head/arms. Decode that layer from the supplied
# faceoff VRAM capture, preserving the original sprite/background alignment.
ram=args.capture.with_suffix('.wram').read_bytes();vram=args.capture.with_suffix('.vram').read_bytes()
map_at=(0x9a&127)*32768+(0xd6a6&32767);cols,rows=struct.unpack_from('<HH',rom,map_at)
assert (cols,rows)==(12,10)
base=struct.unpack_from('<H',ram,0x35aa)[0]+struct.unpack_from('<H',ram,0x35ba)[0]
background=np.zeros((80,96),np.uint8)
for y in range(rows):
 for x in range(cols):
  t=(struct.unpack_from('<H',rom,map_at+6+(y*cols+x)*2)[0]+base)&65535
  at=16384+(t&1023)*32;q=tile(vram[at:at+32])
  if t&0x4000:q=q[:,::-1]
  if t&0x8000:q=q[::-1]
  background[y*8:y*8+8,x*8:x*8+8]=maps[q+((t>>10)&7)*16]
body=np.zeros((40,48),np.uint8)
for y in range(40):
 for x in range(48):
  h=np.bincount(background[y*2:y*2+2,x*2:x*2+2].ravel(),minlength=16)
  body[y,x]=max(range(1,16),key=lambda c:(int(h[c])+(0.25 if c in [2,1,5] else 0),-c))
assert np.count_nonzero(body[10:34,24:38]==1)>60,'Referee body is missing from the static layer'
frames.append(body)
# Shared RLE rows: high nibble is source palette index; low nibble run-1.
data=bytearray();indexes=[];unique={}
for p in frames:
 for row in p:
  row=bytes(row)
  if row not in unique:
   unique[row]=len(data);x=0
   while x<48:
    end=x+1
    while end<min(x+16,48) and row[end]==row[x]:end+=1
    data.append((row[x]<<4)|(end-x-1));x=end
  indexes.append(unique[row])
asset=args.assets;header='#pragma once\n#include <avr/pgmspace.h>\n#define FACEOFF_WIDTH 48\n#define FACEOFF_HEIGHT 40\nstatic const uint16_t faceoff_rows[] PROGMEM={'+','.join(map(str,indexes))+'};\nstatic const uint8_t faceoff_data[] PROGMEM={'+','.join(map(str,data))+'};\n';(asset/'faceoff.h').write_text(header)
report=dict(source_frames=list(range(423,433)),background_source="Original FaceOffMap/BG1 capture, including referee torso and legs",background_rows=40,width=48,height=40,shared_rows=len(unique),flash_bytes=len(data)+2*len(indexes),data_bytes=len(data),encoding='shared rows, palette nibble and run length minus one')
(asset/'faceoff.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
# Contact sheet is inspection-only, not a runtime dependency.
lut=np.frombuffer((asset/'allposes-lut.bin').read_bytes(),np.uint8)[:16];pal=(asset/'palette.bin').read_bytes();rgb=np.array([(int(v&7)*255//7,int(v>>3&7)*255//7,int(v>>6)*255//3) for v in pal],np.uint8);sheet=np.zeros((120,240,3),np.uint8)
for n,p in enumerate(frames):
 pix=rgb[p if n>=6 else lut[p]];pix[p==0]=rgb[6];sheet[n//5*40:n//5*40+40,n%5*48:n%5*48+48]=pix
Image.fromarray(sheet).resize((960,480),Image.Resampling.NEAREST).save(asset/'faceoff-preview.png')
