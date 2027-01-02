#!/usr/bin/env python3
"""Create a native Mode 74 scanout/blitter probe from supplied graphics only."""
from pathlib import Path
import re,json,hashlib
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'mode74'
work=ROOT/'build/mode74';boards=(work/'boards.bin').read_bytes();frames=(work/'frames.bin').read_bytes()
# A deterministic classic scene; retain its HUD, without its actors.
frame=300
b=bytearray(boards[frame*8192:(frame+1)*8192]);b[:512]=frames[frame*8192:frame*8192+512]
header=(ROOT/'data/QbertCoprocAssets.h').read_text()
def data(name):return [int(x) for x in re.search(r'\b'+name+r'\[\].*?=\s*\{(.*?)\};',header,re.S)[1].replace('\n','').split(',') if x.strip()]
pal=bytes(data('cp_palette'))
# Clearly label the scanout probe instead of retaining the captured NET1 marker.
def pixel(x,y,c):
 at=y*64+x//2;b[at]=(b[at]&15)|(c<<4) if not x&1 else (b[at]&240)|c
for yy in range(1,8):
 for xx in range(56,77):pixel(xx,yy,0)
font=data('cp_font')
for ci,ch in enumerate('M74'):
 for xx in range(3):
  bits=font[(ord(ch)-32)*3+xx]
  for yy in range(5):
   if bits&(1<<yy):pixel(56+ci*4+xx,2+yy,6)
tiles=[bytes(32)];mapping=[]
for y in range(0,128,8):
 mapping.append(0)
 for x in range(0,64,4):
  t=b''.join(b[(y+r)*64+x:(y+r)*64+x+4] for r in range(8))
  if t not in tiles:tiles.append(t)
  mapping.append(tiles.index(t))
 mapping.append(0)
assert len(tiles)<=192
source=(ROOT/'reference/qbert08-gfx.bin').read_bytes()
# Match the existing asset generator's opaque-black convention (source 2).
images=[];masks=[]
for player in range(2):
 im=[];mask=[]
 for y in range(16):
  row=[];black=0
  for x in range(16):
   xx=x+8;v=source[y*64+xx//2];c=(v>>(4 if xx&1 else 0))&15
   if c==2:black|=1<<x;c=0
   if player:c={9:12,4:1,10:6}.get(c,c)
   row.append(c)
  im.append(row);mask.extend((black&255,black>>8))
 image=bytearray()
 for ty in range(0,16,8):
  for tx in range(0,16,8):
   for yy in range(ty,ty+8):
    for xx in range(tx,tx+8,2):image.append(im[yy][xx]*16+im[yy][xx+1])
 images.append(bytes(image));masks.append(bytes(mask))
blob=bytearray(0x100)+b''.join(tiles)+bytes((192-len(tiles))*32)
# Correct descriptor address adjustments for Mode 74's signed multiplication.
blob[:5]=bytes([0x18,0x81,0x81,0xa1,0x13])
blob[0x20:0x40]=bytes(32)
blob[0x40:0x50]=pal
blob[0x50:0x70]=b''.join((0x900+18*r).to_bytes(2,'little') for r in range(16))
sprite_off=0x8000+len(blob);blob.extend(b''.join(images));black_off=0x8000+len(blob);blob.extend(b''.join(masks))
map_off=0x8000+len(blob);blob.extend(mapping)
(OUT/'assets.bin').write_bytes(blob)
(OUT/'assets.S').write_text('.section .tiles,"a",@progbits\n.global qbert_mode74_assets\nqbert_mode74_assets:\n.incbin "assets.bin"\n')
(OUT/'assets.h').write_text(f'#define PROBE_SPRITES {sprite_off}u\n#define PROBE_BLACK {black_off}u\n#define PROBE_MAP {map_off}u\n#define PROBE_TILE_COUNT {len(tiles)}u\n')
(OUT/'reference-background.bin').write_bytes(b)
report=dict(reference_frame=frame,background_tiles=len(tiles),original_palette=list(pal),native_canvas=[128,128],hardware_canvas=[144,180],asset_sha256=hashlib.sha256(blob).hexdigest(),reference_background_sha256=hashlib.sha256(b).hexdigest(),purpose='Scanout and sprite feasibility probe; not a playable Qbert port')
(ROOT/'verification/mode74-assets.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
