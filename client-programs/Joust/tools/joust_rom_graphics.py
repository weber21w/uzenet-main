"""ROM-derived MARIA scenery and palette references; no runtime framebuffer."""
from pathlib import Path
import json,re
from functools import lru_cache
from mode13_palette import MODE13_PALETTE_RGB888,pack_extended_pair,map_ntsc_color
ROOT=Path(__file__).resolve().parents[1]
NTSC=json.loads((ROOT/'assets/atari7800_ntsc_palette.json').read_text())['rgb']
@lru_cache(maxsize=None)
def atari_color(code):
 return map_ntsc_color(code)
@lru_cache(maxsize=None)
def asm_table(name,count):
 text=(ROOT/'assets/disassembly.txt').read_text();lines=text.splitlines();begin=next(i for i,line in enumerate(lines) if line.strip()==name)+1;out=[]
 for line in lines[begin:]:
  line=line.split(';')[0].strip()
  if not line:continue
  if not line.startswith('.byte'):break
  for high,low,plain in re.findall(r'>\$([0-9A-Fa-f]+)|<\$([0-9A-Fa-f]+)|\$([0-9A-Fa-f]+)',line):out.append((int(high,16)>>8) if high else (int(low,16)&255) if low else int(plain,16))
  if len(out)>=count:return out[:count]
 raise ValueError((name,count,len(out)))
PALETTES=asm_table('GamePalette',24)
def blank():return [[None]*160 for _ in range(192)]
def paint(dst,objects,delta=0,overrides=None,details=False):
 from joust_background_details import shade_pixel
 rom=(ROOT/'assets/Joust (USA).bin').read_bytes();lo=asm_table('BackgroundSpriteGfxLoLUT',33);hi=asm_table('BackgroundSpriteGfxHiLUT',33);pw=asm_table('BackgroundSpritePaletteWidthLUT',33);xs=asm_table('BackgroundSpriteXCoordLUT',33)
 dl=[a|(b<<8) for a,b in zip(asm_table('GameDLStartLutLo',33),asm_table('GameDLStartLutHi',33))];ends=[a|(b<<8) for a,b in zip(asm_table('DisplayListLoLUT',24),asm_table('DisplayListHiLUT',24))]
 for obj in sorted(objects,key=lambda i:dl[i]):
  old=(lo[obj],pw[obj],xs[obj],hi[obj])
  if overrides and obj in overrides:
   lo[obj],pw[obj],xs[obj]=overrides[obj][:3]
   if len(overrides[obj])>3:hi[obj]=overrides[obj][3]
  zone=max(i for i,start in enumerate(ends) if start<=dl[obj]);palette=PALETTES[(pw[obj]>>5)*3:(pw[obj]>>5)*3+3]
  for y in range(8):
   for byte in range(32-(pw[obj]&31)):
    addr=((hi[obj]+7-y)<<8)+lo[obj]+byte
    v=0 if addr&0x1000 else rom[addr-0x8000]
    for px in range(4):
     color=(v>>(6-px*2))&3;x=(xs[obj]+byte*4+px+delta)&255
     if color and x<160:
      ink=atari_color(palette[color-1])
      if details:ink=shade_pixel((old[2]+byte*4+px)&255,zone*8+y,ink)
      dst[zone*8+y][x]=ink
  lo[obj],pw[obj],xs[obj],hi[obj]=old
 return dst
PLATFORM_OBJECTS=((10,),(8,),(7,9),(4,5,6),(2,3),(1,),(0,))
@lru_cache(maxsize=1)
def _build_scenery(details=True):
 layers=[paint(blank(),objs,details=details) for objs in PLATFORM_OBJECTS];scene=paint(blank(),range(33),details=details);tiles=[];index={};maps=[];meta=[]
 def add(pixels):
  flat=tuple(v or 0 for row in pixels for v in row)
  if not any(flat):return 0
  if flat not in index:index[flat]=23+len(tiles);tiles.append(flat)
  return index[flat]
 for platform,objs in enumerate(PLATFORM_OBJECTS):
  variants=[layers[platform]]
  points=[(x,y) for layer in variants for y,row in enumerate(layer) for x,v in enumerate(row) if v is not None]
  x0=min(x for x,y in points)//8;y0=min(y for x,y in points)//8;x1=max(x for x,y in points)//8;y1=max(y for x,y in points)//8
  offsets=[]
  for layer in variants:
   offsets.append(len(maps))
   for ty in range(y0,y1+1):
    for tx in range(x0,x1+1):
     pixels=[[layer[ty*8+y][tx*8+x] for x in range(8)] for y in range(8)]
     if any(v is not None for row in pixels for v in row):
      # Permanent ledges share one cell at the lower-right corner.
      for y in range(8):
       for x in range(8):
        if pixels[y][x] is None:
         for other in (1,2,3):
          if other!=platform and layers[other][ty*8+y][tx*8+x] is not None:pixels[y][x]=layers[other][ty*8+y][tx*8+x]
     maps.append(add(pixels))
  meta.append([x0,y0,x1-x0+1,y1-y0+1,offsets[0]])
 bottom=[]
 for ty in range(20,23):
  for tx in range(20):bottom.append(add([[scene[ty*8+y][tx*8+x] for x in range(8)] for y in range(8)]))
 # Precompute the actual moving bridge strips; flames return towards the
 # edges later, but the bridge strips themselves do not grow back.
 bridge=[]
 for side in range(2):
  phases=[]
  for step in range(31):
   obj=11 if side==0 else 12
   x=(0xFD+step)&255 if side==0 else 0x82-step
   image=paint(blank(),range(33),overrides={obj:(0,0x18,x)},details=details)
   assert all(image[y][px]==scene[y][px] for y in range(160,168) for px in range(160) if not (px<32 if side==0 else px>=128)),('bridge patch bounds',side,step)
   phases.append([add([row[col*8:col*8+8] for row in image[160:168]]) for col in (range(4) if side==0 else range(16,20))])
  bridge.append(phases)
 spawn=[]
 for obj in (14,9,5,3):
  image=paint(blank(),[obj],details=details);points=[(x,y) for y,row in enumerate(image) for x,v in enumerate(row) if v is not None]
  x0=min(x for x,y in points)//8;y0=min(y for x,y in points)//8
  variants=[]
  for lo,pw in ((0xB6,0x7C),(0xBA,0x7C),(0xBA,0x9C)):
   image=paint(blank(),range(33),overrides={obj:(lo,pw,asm_table('BackgroundSpriteXCoordLUT',33)[obj])},details=details)
   variants.append([add([row[col*8:col*8+8] for row in image[y0*8:y0*8+8]]) for col in range(x0,x0+3)])
  spawn.append((x0,y0,variants))
 return tiles,meta,maps,bottom,scene,bridge,spawn

def build_scenery(details=True):return _build_scenery(details)[:5]

def lava_pixels():
 rom=(ROOT/'assets/Joust (USA).bin').read_bytes();rows=[]
 for y in range(8):
  row=[]
  for b in range(2):
   value=rom[((0xAF-y)<<8)+0x8E+b-0x8000]
   for x in range(4):
    color=(value>>(6-2*x))&3;row.append(atari_color(PALETTES[3+color-1]) if color else 0)
  rows.append(row)
 return rows

def write_header(path):
 tiles,meta,maps,bottom,_=build_scenery()
 def array(name,values):return 'static const u8 '+name+'[] '+('JOUST_SCENERY_TAIL' if name in ('JoustRomSpawnPositions','JoustRomSpawnCells') else 'JOUST_FLASH')+' = {'+','.join(map(str,values))+'};\n'
 text='/* Generated from the ROM MARIA display-list tables. */\n'
 text+='#if defined(__AVR__) && JOUST_NATIVE_VIDEO\n#define JOUST_SCENERY_TAIL __attribute__((section(".joust_bg_tail")))\n#else\n#define JOUST_SCENERY_TAIL JOUST_FLASH\n#endif\n'
 text+='static const u8 JoustRomPlatforms[7][5] JOUST_FLASH = {'+','.join('{'+','.join(map(str,row))+'}' for row in meta)+'};\n'
 text+=array('JoustRomPlatformCells',maps)+array('JoustRomBottomCells',bottom)
 _,_,_,_,_,bridge,spawn=_build_scenery()
 patterns=[]
 for side in range(2):
  start=2 if side else 3;outer=3 if side else 0;inner=3-outer
  row=[bridge[side][start+i][outer] for i in range(9)]+[bridge[side][min(30,start+24+i)][inner] for i in range(5)]
  for step in range(31):
   for x in range(4):
    k=3-x if side else x;delta=max(0,step-start-k*8)
    assert row[9+delta if k==3 else min(8,delta)]==bridge[side][step][x]
  patterns.extend(row)
 text+=array('JoustRomBridgePatterns',patterns)
 text+=array('JoustRomSpawnPositions',[v for x,y,_ in spawn for v in (x,y)])
 text+=array('JoustRomSpawnCells',[v for _,_,variants in spawn for cells in variants for v in cells])
 path.write_text(text)
 return len(tiles)
if __name__=='__main__':
 tiles,meta,maps,bottom,scene=build_scenery();print('ROM scenery tiles',len(tiles),'map bytes',len(maps)+len(bottom)+42,'rects',meta)
 from rip_7800_gfx import write_indexed_png,scale_pixels
 write_indexed_png(ROOT/'generated/rom-scenery-preview.png',scale_pixels([[v or 0 for v in row] for row in scene[:184]],3),MODE13_PALETTE_RGB888)
