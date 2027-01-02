#!/usr/bin/env python3
"""Convert the supplied NES CHR/metasprites into colored stock Mode 74 tiles.
Game silhouettes, cube pixels and alphanumeric glyphs come from the supplied
cartridge; native punctuation completes its non-ASCII font mapping. All NES
metasprite pixels, dimensions and origins are retained at their original scale.
"""
from pathlib import Path
from collections import Counter
import hashlib,json
from PIL import Image,ImageDraw
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'mode74/game'
source=(ROOT/'reference/nes/Qbert-USA.nes').read_bytes()
assert hashlib.sha256(source).hexdigest()=='4e917d7801d8009b6b0318848f2eee44e0af3008375b726e796f3d2803c3c096'
prg=source[16:32784];chr=source[32784:]
def byte(at):return prg[at-0x8000]
def word(at):return byte(at)|(byte(at+1)<<8)
def tile(index):
 raw=chr[index*16:index*16+16]
 return [[((raw[y]>>(7-x))&1)|(((raw[y+8]>>(7-x))&1)<<1) for x in range(8)] for y in range(8)]
def packed(im):return bytes((row[x]<<4)|row[x+1] for row in im for x in range(0,8,2))
def unpacked(data):return [[(data[y*4+x//2]>>(0 if x&1 else 4))&15 for x in range(8)] for y in range(8)]
# The original isolated cube is four NES background tile rows (BC82).
cube=[[0]*32 for _ in range(32)]
for ty,at in enumerate([0xbd13,0xbd23,0xbd27,0xbd2b]):
 for tx in range(4):
  pixels=tile(byte(at+tx))
  for y in range(8):cube[ty*8+y][tx*8:tx*8+8]=pixels[y]
operations=[];operation_ids={};piece_ops=[]
for part in range(16):
 for color in range(3):
  op=bytes(color+1 if (c:=cube[(part//4)*8+y][(part%4)*8+x])==1 else {2:6,3:5}.get(c,0) for y in range(8) for x in range(8))
  if op not in operation_ids:operation_ids[op]=len(operations);operations.append(op)
  piece_ops.append(operation_ids[op])
# Enumerate every legal overlap, every intermediate tile and every color
# combination on the nine original board layouts. Arbitrary permutations of
# unrelated cube pieces are not geometrically possible and need no ROM tiles.
states=[bytes(64)];indices={states[0]:0};transitions={}
for level in range(9):
 layers={};pointer=word(0xbdab+level*2)
 for row in range(7):
  bits=byte(pointer+row)
  for col in range(8):
   if not bits&(128>>col):continue
   x=byte(0xc87a+((row*8+col)&15));y=48+row*24
   for part in range(16):layers.setdefault((x//8+part%4,y//8+part//4),[]).append(part)
 for pieces in layers.values():
  variants={0}
  for part in pieces:
   nexts=set()
   for old in variants:
    for color in range(3):
     op=piece_ops[part*3+color];new=bytes(pixel or under for under,pixel in zip(states[old],operations[op]))
     if new not in indices:indices[new]=len(states);states.append(new)
     target=indices[new];transitions[old,op]=target;nexts.add(target)
   variants=nexts
assert len(states)<128
combine=bytes(transitions.get((old,op),255) for old in range(len(states)) for op in range(len(operations)))
board_count=len(states);tiles=[packed([list(s[y*8:y*8+8]) for y in range(8)]) for s in states]
# Original NES font, with native punctuation for its non-ASCII positions.
# Space reuses blank board tile zero.
font_lookup=[];font_base=len(tiles);font_patterns={}
for ch in range(32,96):
 pixels=tile(ch) if ((48<=ch<=57) or (65<=ch<=90) or ch==58) else [[0]*8 for _ in range(8)]
 if ch in [33,45,46,47,60,62,94]:
  pixels=[[0]*8 for _ in range(8)]
  if ch==33:
   for y in [0,1,2,3,4,6]:pixels[y][3]=pixels[y][4]=1
  elif ch==45:
   for x in range(1,7):pixels[3][x]=1
  elif ch==46:pixels[6][3]=pixels[6][4]=1
  elif ch==47:
   for y in range(7):pixels[y][6-y]=1
  elif ch==94:
   for y in range(4):pixels[y][3-y]=pixels[y][3+y]=1
  else:
   for y in range(7):pixels[y][(2+(3-abs(3-y))) if ch==62 else (5-(3-abs(3-y)))]=1
 data=packed([[7 if c else 0 for c in row] for row in pixels])
 if not any(data):font_lookup.append(0);continue
 if data not in font_patterns:font_patterns[data]=len(tiles);tiles.append(data)
 font_lookup.append(font_patterns[data])
# Four sprite subpalettes, recolored by actor family. Entries 1-3 remain
# dedicated to board progress, so no sprite changes color with the cubes.
def family(code):
 if code<=8:return 'orange'
 if code<=16:return 'blue'
 if code<=18:return 'green'
 if code<=20:return 'purple'
 if code<=22:return 'red'
 if code<=30:return 'pink'
 if code<=38:return 'green'
 if code<=46:return 'purple'
 if code<=54:return 'blue'
 if code<=62:return 'purple'
 return 'disc'
roles={'orange':(8,7,4),'blue':(12,7,14),'green':(11,7,5),'purple':(13,7,14),'red':(9,7,4),'pink':(9,7,13),'disc':(10,7,9)}
frame_origins=[]
def frame(code):
 pointer=word(0x933e+code*2);head=byte(pointer)
 if not head:return [[0]*8 for _ in range(8)]
 assert head&64 and not head&128,(code,hex(head))
 parts=[]
 for i in range(head&63):
  yy,tt,aa,xx=[byte(pointer+1+i*4+k) for k in range(4)]
  parts.append((xx-256 if xx>127 else xx,yy-256 if yy>127 else yy,tt,aa))
 left=min(x for x,y,t,a in parts);top=min(y for x,y,t,a in parts)
 right=max(x+8 for x,y,t,a in parts);bottom=max(y+8 for x,y,t,a in parts)
 pixels=[[0]*(right-left) for _ in range(bottom-top)]
 for x,y,t,a in reversed(parts):
  pattern=tile(0x100+t)
  for yy in range(8):
   for xx in range(8):
    c=pattern[7-yy if a&128 else yy][7-xx if a&64 else xx]
    if c:pixels[y-top+yy][x-left+xx]=c
 height=bottom-top;width=right-left
 frame_origins.append((left,top,width,height))
 image=pixels;kind=family(code);main,eye,shadow=roles[kind]
 result=[[0]*width for _ in range(height)]
 for y in range(height):
  for x in range(width):
   c=image[y][x]
   if c==1:
    color=main
    # A thin highlight on the original silhouette improves RGB332 readability.
    if kind=='orange' and (not y or not image[y-1][x]):color=10
    elif kind=='blue' and (not y or not image[y-1][x]):color=14
    elif kind=='purple' and (not y or not image[y-1][x]):color=14
    elif y>=height-2 and kind=='orange':color=shadow
   elif c==2:color=eye
   elif c==3:color=shadow
   else:color=0
   result[y][x]=color
 return result
sprites=[];sprite_patterns={};frame_images=[];frame_info=[];grids=[];frequency=Counter()
for code in range(70):
 frame_origins.clear();im=frame(code) if code else [[0]*8 for _ in range(8)];frame_images.append(im)
 dx,dy,width,height=frame_origins[0] if frame_origins else (0,0,8,8)
 assert -128<=dx<128 and -128<=dy<128
 frame_info.append((len(grids),dx,dy,width,height))
 for oy in range(0,height,8):
  for ox in range(0,width,8):
   piece=[[im[y][x] if y<height and x<width else 0 for x in range(ox,ox+8)] for y in range(oy,oy+8)]
   if not any(map(any,piece)):entry=65535
   else:
    normal=packed(piece);flipped=packed([row[::-1] for row in piece]);canonical=min(normal,flipped);flip=32768 if canonical!=normal else 0
    if canonical not in sprite_patterns:sprite_patterns[canonical]=len(sprites);sprites.append(canonical)
    entry=sprite_patterns[canonical]|flip;frequency[entry&32767]+=8 if code<=16 or 63<=code<=66 else 4 if 59<=code<=62 else 1
   grids.append(entry)
# Frequent sprite tiles can be placed directly in VRAM over empty background,
# saving RAM tiles without dropping alpha pixels or shifting actor positions.
order=sorted(range(len(sprites)),key=lambda i:(-frequency[i],i));remap={old:new for new,old in enumerate(order)}
sprites=[sprites[i] for i in order];grids=[65535 if v==65535 else remap[v&32767]|(v&32768) for v in grids]
# Decode every stored pose back through its flip/index table. This also
# checks that no two colored source poses were merged incorrectly.
decoded=0
for code,image in enumerate(frame_images):
 start,dx,dy,width,height=frame_info[code];cols=(width+7)//8
 for oy in range(0,height,8):
  for ox in range(0,width,8):
   expected=[[image[y][x] if y<height and x<width else 0 for x in range(ox,ox+8)] for y in range(oy,oy+8)]
   entry=grids[start+(oy//8)*cols+ox//8];actual=unpacked(sprites[entry&32767]) if entry!=65535 else [[0]*8 for _ in range(8)]
   if entry!=65535 and entry&32768:actual=[row[::-1] for row in actual]
   assert actual==expected,(code,ox,oy);decoded+=1
# Palette uses the Uzebox's native BBGGGRRR layout. The three top-face roles
# change per level; side shading, text and actor colors are independent.
def rgb(r,g,b):return round(r*7/255)|(round(g*7/255)<<3)|(round(b*3/255)<<6)
palette_rgb=[(0,0,0),(28,137,222),(255,208,54),(108,235,174),(148,67,22),(56,71,111),(129,164,184),(255,248,224),(255,139,32),(238,71,112),(255,213,71),(84,224,112),(40,215,255),(175,81,225),(143,191,255),(0,0,0)]
level_rgb=[[(28,137,222),(255,208,54),(108,235,174)],[(46,160,209),(238,122,45),(255,222,98)],[(127,83,194),(91,222,155),(255,219,83)],[(51,152,206),(238,106,157),(255,223,116)],[(43,133,190),(128,214,116),(255,215,76)],[(139,79,186),(248,143,74),(255,228,145)],[(29,152,157),(126,151,237),(255,215,91)],[(97,113,191),(228,110,152),(132,233,185)],[(121,78,174),(235,147,51),(255,235,160)]]
assert rgb(*palette_rgb[12])!=rgb(*palette_rgb[1]), 'Player two must contrast with the starting cubes after RGB332 quantization'
BASE=0xD200;rom_sprite_first=len(tiles);rom_sprites=80
tiles+=sprites[:rom_sprites]
blob=bytearray(0x100)+b''.join(tiles)
blob[:5]=bytes([0x00,(BASE+256)>>8,(BASE+256)>>8,((BASE+256)>>8)+32,0x10]);blob[0x20:0x40]=bytes(32)
blob[5:10]=bytes([0x00,(BASE+256)>>8,(BASE+256)>>8,((BASE+256)>>8)+32,0x09])
blob[0x40:0x60]=b''.join((0x7e0+24*r if r<8 else 0x7e0).to_bytes(2,'little') for r in range(16))
idx=BASE+len(blob)
for start,dx,dy,width,height in frame_info:blob.extend(start.to_bytes(2,'little')+bytes([dx&255,dy&255,width,height,(width+7)//8]))
grid=BASE+len(blob);blob.extend(b''.join(v.to_bytes(2,'little') for v in grids))
fontidx=BASE+len(blob);blob.extend(font_lookup)
comb=BASE+len(blob);blob.extend(transitions.get((0,op),255) for op in range(len(operations)))
offsets=[0];pairs=bytearray()
for old in range(len(states)):
 if old:
  for op in range(len(operations)):
   if (old,op) in transitions:pairs.extend([op,transitions[old,op]])
 offsets.append(len(pairs)//2)
for (old,op),expected in transitions.items():
 actual=transitions.get((0,op),255) if not old else next((pairs[at*2+1] for at in range(offsets[old],offsets[old+1]) if pairs[at*2]==op),255)
 assert actual==expected
comboff=BASE+len(blob);blob.extend(offsets);combpair=BASE+len(blob);blob.extend(pairs)
opidx=BASE+len(blob);blob.extend(piece_ops)
def tile_hash(data):
 h=0
 for b in data:h=(((h<<1)|(h>>7))&255)^b
 return h
hashidx=BASE+len(blob);blob.extend(bytes(v for h,i in sorted((tile_hash(data),i) for i,data in enumerate(tiles)) for v in (h,i)))
pal=BASE+len(blob);blob.extend(rgb(*c) for c in palette_rgb);levels=BASE+len(blob);blob.extend(rgb(*c) for level in level_rgb for c in level)
assert BASE+len(blob)<=61440,(len(blob),len(sprites),len(tiles))
sprite_data=b''.join(sprites)
if not (OUT/'sprite-tiles.bin').exists() or (OUT/'sprite-tiles.bin').read_bytes()!=sprite_data:(OUT/'sprite-tiles.bin').write_bytes(sprite_data)
(OUT/'tiles.bin').write_bytes(blob);(OUT/'tiles.S').write_text('.section .tiles,"a",@progbits\n.global stock_assets\nstock_assets:\n.incbin "tiles.bin"\n')
(OUT/'assets.h').write_text(f'''/* Generated from the supplied NES cartridge by tools/nes/graphics.py. */
#define STOCK_ASSET_BASE {BASE}u
#define STOCK_TILE_BASE {BASE+256}u
#define STOCK_FRAME_TABLE {idx}u
#define STOCK_FRAME_COUNT {len(frame_info)}u
#define STOCK_FRAME_GRID {grid}u
#define STOCK_ROM_SPRITE_FIRST {rom_sprite_first}u
#define STOCK_ROM_SPRITES {rom_sprites}u
#define STOCK_SPRITE_CACHE 65536UL
#define STOCK_FONT_INDEX {fontidx}u
#define STOCK_COMBINE {comb}u
#define STOCK_COMBINE_OFFSETS {comboff}u
#define STOCK_COMBINE_PAIRS {combpair}u
#define STOCK_CUBE_OPS {opidx}u
#define STOCK_OP_COUNT {len(operations)}u
#define STOCK_ROM_HASHES {hashidx}u
#define STOCK_PALETTE {pal}u
#define STOCK_LEVEL_PALETTES {levels}u
#define STOCK_TILES {len(tiles)}u
#define STOCK_BOARD_TILES {board_count}u
#define STOCK_FONT_BASE {font_base}u
#define STOCK_VIEW_WIDTH 192
#define STOCK_VIEW_HEIGHT 64
#define STOCK_VIEW_TILES 24
#define STOCK_SCANLINES 64
#define STOCK_RAM_TILES 67u
#define STOCK_RAM_TILE_BASE 0x8a0u
''')
preview=ROOT/'verification/nes-graphics';preview.mkdir(parents=True,exist_ok=True)
def rgb332(c):return ((c&7)*255//7,((c>>3)&7)*255//7,((c>>6)&3)*255//3)
colors=[rgb332(rgb(*c)) for c in palette_rgb]
im=Image.new('RGB',(1400,1680),(12,16,25));draw=ImageDraw.Draw(im)
for code,frame_image in enumerate(frame_images):
 ox=(code%10)*140;oy=(code//10)*240
 for y,row in enumerate(frame_image):
  for x,c in enumerate(row):
   if c:draw.rectangle((ox+x*5,oy+y*5,ox+x*5+4,oy+y*5+4),fill=colors[c])
 draw.text((ox,oy+216),f'NES {code:02X}',fill=(180,200,220))
im.save(preview/'colored-frames.png')
report=dict(result='PASS',source='reference/nes/Qbert-USA.nes',source_sha256=hashlib.sha256(source).hexdigest(),chr_bank=0,metasprite_table='0x933e',board_rom_tiles=board_count,font_rom_tiles=rom_sprite_first-font_base,board_cube_size=[32,32],character_max_size=[max(len(im[0]) for im in frame_images),max(len(im) for im in frame_images)],nes_animation_frame_entries=len(frame_info),sprite_tiles=len(sprites),flash_asset_bytes=len(blob),sprite_cache_bytes=len(sprites)*32,nes_graphics_ported=True,pico8_graphics_used=False,original_nes_pixel_dimensions=True,added_coloring=['orange/blue teammates','actor family palettes','silhouette highlights','cube face shading','nine level palettes'],nes_frame_origins_retained=True,sprites_horizontal_flip_deduplicated=True,decoded_pose_parts_checked=decoded,board_compositing_operations_checked=len(transitions))
(ROOT/'verification/mode74-stock-assets.json').write_text(json.dumps(report,indent=2)+'\n');(preview/'source.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
