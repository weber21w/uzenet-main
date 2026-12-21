#!/usr/bin/env python3
"""Flatten linked TGB Dual DX captures into external VS graphics and arena rules.
Save-state offsets are verified against exposed WRAM/VRAM and RGB565 palettes.
Inputs stay private; only decoded tiles, maps and object poses are published.
"""
from pathlib import Path
import argparse,json,struct
from extract_first_room import gbc_rgb,c_array

def gbc_palette_color(raw,palette,color):
 offset=(palette*4+color)*2
 r,g,b=gbc_rgb(raw[offset]|(raw[offset+1]<<8))
 # Uzebox port C is BBGGGRRR: blue uses the two HIGH bits. Keep the VS
 # decoder independent of the older Quest conversion helper.
 return (r>>5)|((g>>2)&0x38)|(b&0xc0)

def decode_cgb_tile(memory,bank,tile_id,attr,palette):
 off=tile_id*16 if memory[0xff40]&16 else 0x1000+(tile_id if tile_id<128 else tile_id-256)*16
 vram=bank if attr&8 else memory[0x8000:0xa000];out=[]
 for y in range(8):
  yy=7-y if attr&64 else y;lo,hi=vram[off+yy*2:off+yy*2+2]
  for x in range(8):
   xx=7-x if attr&32 else x;c=((lo>>(7-xx))&1)|(((hi>>(7-xx))&1)<<1)
   out.append(gbc_palette_color(palette,attr&7,c))
 return bytes(out)
from pack_sprite_tiles import flip
ROOT=Path(__file__).resolve().parents[1]
FONT={
' ':[0]*7,'A':[14,17,17,31,17,17,17],'B':[30,17,17,30,17,17,30],
'C':[14,17,16,16,16,17,14],'D':[30,17,17,17,17,17,30],'E':[31,16,16,30,16,16,31],
'F':[31,16,16,30,16,16,16],'G':[14,17,16,23,17,17,15],'H':[17,17,17,31,17,17,17],
'I':[14,4,4,4,4,4,14],'J':[7,2,2,2,18,18,12],'K':[17,18,20,24,20,18,17],
'L':[16,16,16,16,16,16,31],'M':[17,27,21,21,17,17,17],'N':[17,25,21,19,17,17,17],
'O':[14,17,17,17,17,17,14],'P':[30,17,17,30,16,16,16],'Q':[14,17,17,17,21,18,13],
'R':[30,17,17,30,20,18,17],'S':[15,16,16,14,1,1,30],'T':[31,4,4,4,4,4,4],
'U':[17,17,17,17,17,17,14],'V':[17,17,17,17,17,10,4],'W':[17,17,17,21,21,21,10],
'X':[17,17,10,4,10,17,17],'Y':[17,17,10,4,4,4,4],'Z':[31,1,2,4,8,16,31],
'0':[14,17,19,21,25,17,14],'1':[4,12,4,4,4,4,14],'2':[14,17,1,2,4,8,31],
'3':[30,1,1,14,1,1,30],'4':[2,6,10,18,31,2,2],'5':[31,16,16,30,1,1,30],
'6':[14,16,16,30,17,17,14],'7':[31,1,2,4,8,8,8],'8':[14,17,17,14,17,17,14],
'9':[14,17,17,15,1,1,14],':':[0,4,4,0,4,4,0],'-':[0,0,0,31,0,0,0],
'/':[1,2,2,4,8,8,16],'!':[4,4,4,4,4,0,4],'>':[16,8,4,2,4,8,16]}

def state(path):
 raw=path.read_bytes();assert len(raw)%2==0
 result=[]
 for seat in range(2):
  b=raw[seat*len(raw)//2:(seat+1)*len(raw)//2];v=b[41048:57432]
  pal=b[58899:59027];a=struct.unpack('<64H',pal);mapped=struct.unpack_from('<64H',b,59027)
  assert all(((c&31)<<11)|((c&0x3e0)<<1)|((c&0x200)>>4)|((c&0x7c00)>>10)==d for c,d in zip(a,mapped))
  m=bytearray(65536);m[0x8000:0xa000]=v[:8192];m[0xff40]=b[8]
  result.append((b,v,pal,m))
 return result

def tile(st,off,x,y):
 b,v,pal,m=st;i=off+y*32+x
 return decode_cgb_tile(m,v[8192:],v[i],v[8192+i],pal[:64])

def build(source):
 for value,expected in [(0,0),(31,6),(31<<5,40),(31<<10,136),(32767,255)]:
  assert gbc_palette_color(value.to_bytes(2,"little"),0,0)==expected
 reference=state(source/'stage01.state')[1]
 def meta(st,off,x,y):return [tile(st,off,x+dx,y+dy) for dy in range(2) for dx in range(2)]
 floor=meta(reference,0x1800,7,3);hole=meta(reference,0x1800,13,9)
 assert reference[1][0x1800+9*32+13]==0x22 and hole!=floor
 cabbage=meta(reference,0x1800,9,5);tunnel=meta(reference,0x1c00,11,7)
 under_hole=meta(reference,0x1c00,9,9)
 trail=meta(state(source/'pose0-up-32.state')[1],0x1800,7,7)
 boots_st=state(source/'stage07.state')[1]
 boot_surface=meta(boots_st,0x1800,15,15);boot_under=meta(boots_st,0x1c00,15,9)
 scenes=[];arenas=[];sprite_tiles=[];lookup={};poses={}
 def sprite(p):
  p=bytes(p)
  if p not in lookup:
   i=len(sprite_tiles);sprite_tiles.append(list(p))
   for f in range(4):lookup.setdefault(flip(p,f),(i,f))
  return lookup[p]
 # Ground cabbages are stamped, while a held/thrown cabbage uses the same pixels.
 cab_pose=[sprite([1 if c==0 else c for c in p]) for p in cabbage]
 selected={f'pose{role}-{direction}-{tick:02d}' for role in (0,1) for direction in ('up','down','left','right') for tick in (4,12)}
 selected.update(('pose0-a-96','pose1-a-12','pose1-b-24','pose1-b-48'))
 captures=[(f,int(f.stem[4]),False) for f in sorted(source.glob('pose*.state')) if f.stem in selected]
 fidelity=ROOT/'build/vs-fidelity'
 extra_groups=[('muddy_walk',[f'actor0-1-{d}-{t:02d}' for d in ('up','down','left','right') for t in (8,16,24,32)]),
               ('jinbe_walk',[f'actor1-1-{d}-{t:02d}' for d in ('up','down','left','right') for t in (8,16,24,32)]),
               ('jinbe_swing',[f'farmer-{d}-swing-{t:02d}' for d in ('up','down','left','right') for t in (12,24,40,48)]),
               ('jinbe_throw',[f'farmer-{d}-throw-{t:02d}' for d in ('up','down','left','right') for t in (8,16)]),
               ('jinbe_unarmed',[f'farmer-{d}-throw-96' for d in ('up','down','left','right')])]
 captures.extend((fidelity/(name+'.state'),0 if group=='muddy_walk' else 1,True) for group,names in extra_groups for name in names)
 for f,role,anchored in captures:
  st=state(f)[role];b,v,pal,m=st;oam=b[57560:57720]
  # OAM is rebuilt when Muddy surfaces: the farmer then precedes him.
  # Select by the original actor palette/tile range, never fixed Muddy slots.
  slots=[i for i in range(18) if 0<oam[i*4]<160 and 0<oam[i*4+1]<168 and
      ((role==1 and (oam[i*4+3]&7)==4) or (role==0 and 0x60<=oam[i*4+2]<0x98 and (oam[i*4+3]&7)==0))]
  assert len(slots)==4 if role==0 else 4<=len(slots)<=6,(f.name,slots)
  valid=[oam[i*4:i*4+4] for i in slots]
  ox=min(p[1] for p in valid);oy=min(p[0] for p in valid)
  if anchored:
   base=8280+(0x220 if role==0 else 0x200)
   assert b[base]==1,(f.name,'actor missing')
   ox=b[base+7]-48;oy=b[base+3]-(8 if role==1 else 0)
  if role==1 and 'swing' in f.stem:
   slots += [i for i in range(14,18) if 0<oam[i*4]<160 and 0<oam[i*4+1]<168 and oam[i*4+2]<0xc0 and (oam[i*4+3]&7)==0]
  pose=[]
  for i in slots:
   y,x,t,a=oam[i*4:i*4+4]
   if not (1<=x<168 and 1<=y<160 and -24<=x-ox<=32 and -24<=y-oy<=32):continue
   off=t*16+(8192 if a&8 else 0);p=[]
   for yy in range(8):
    lo,hi=v[off+yy*2:off+yy*2+2]
    for xx in range(8):
     c=((lo>>(7-xx))&1)|(((hi>>(7-xx))&1)<<1)
     col=gbc_palette_color(pal[64:],a&7,c) if c else 0
     p.append((col or 1) if c else 0)
   index,flags=sprite(p)
   pose += [x-ox,y-oy,index,flags^((a>>5)&3)]
  poses[f.stem]=pose
 # The flying hoe occupies OAM 14..16 after the farmer releases it.
 def pieces(st,entries):
  b,v,pal,m=st;oam=b[57560:57720];items=[oam[i*4:i*4+4] for i in entries]
  ox=min(p[1] for p in items);oy=min(p[0] for p in items);out=[]
  for y,x,t,a in items:
   p=[];off=t*16+(8192 if a&8 else 0)
   for yy in range(8):
    lo,hi=v[off+yy*2:off+yy*2+2]
    for xx in range(8):
     c=((lo>>(7-xx))&1)|(((hi>>(7-xx))&1)<<1)
     col=gbc_palette_color(pal[64:],a&7,c) if c else 0
     p.append((col or 1) if c else 0)
   out.append((x-ox,y-oy,flip(p,(a>>5)&3)))
  return out
 def hoe_pose(name):
  st=state(source/name)[1];o=st[0][57560:57720]
  slots=[i for i in range(40) if 0x98<=o[i*4+2]<=0x9d and (o[i*4+3]&7)==0 and 1<=o[i*4+1]<168 and 1<=o[i*4]<160]
  assert len(slots)==3,(name,slots)
  pose=[]
  for x,y,p in pieces(st,slots):
   t,f=sprite(p);pose += [x,y,t,f]
  return pose
 rotations=[hoe_pose(f'vs_hoe_rotation{i}.state') for i in range(4)]
 dropped=hoe_pose('vs_hoe_dropped.state')
 maggie_names=[]
 for tick in (900,950,1000,1050,1100):
  st=state(ROOT/f'build/vs-rules-reference/maggie-{tick}.state')[1]
  b,v,pal,m=st;o=b[57560:57720]
  slots=[i for i in range(18) if (o[i*4+3]&7)==5 and 0<o[i*4]<160 and 0<o[i*4+1]<168]
  assert len(slots)==4,(tick,slots)
  origin_x=b[8280+0x247]-48;origin_y=b[8280+0x243]
  minimum_x=min(o[i*4+1] for i in slots);minimum_y=min(o[i*4] for i in slots)
  values=[]
  for x,y,p in pieces(st,slots):
   tile_id,flags=sprite(p);values += [x+minimum_x-origin_x,y+minimum_y-origin_y,tile_id,flags]
  name=f'maggie-{tick}';poses[name]=values;maggie_names.append(name)
 extra_groups.append(('maggie',maggie_names))
 bud=meta(state(source/'vs_regrow_bud.state')[1],0x1800,19,9)
 sprout=meta(state(source/'vs_regrow_sprout.state')[1],0x1800,19,9)
 maggie=[bytearray(p) for p in floor]
 for x,y,p in pieces(state(source/'maggie.state')[1],range(6,10)):
  for yy in range(8):
   for xx in range(8):
    if p[yy*8+xx]:maggie[(y+yy)//8*2+(x+xx)//8][(y+yy)%8*8+(x+xx)%8]=p[yy*8+xx]
 # All scene tiles carry a compact common font and mutable 16x16 stamps.
 alphabet=''.join(FONT)
 for stage in range(16):
  states=state(source/f'stage{stage+1:02d}.state');st=states[1];v=st[1]
  above=[v[0x1800+(3+y*2)*32+7+x*2] for y in range(7) for x in range(9)]
  below=[v[0x1c00+(3+y*2)*32+7+x*2] for y in range(7) for x in range(9)]
  assert above.count(0x80)==8,(stage,above)
  assert set(above)<={0x11,0x80,8,12,0x22,0x26,0x2c,0x2e,0x32,0xfb}
  assert set(below)<={0,4,0x4c,0x4e,0x50,0x56,0x7c,0xfb}
  flags=[(1 if a in (8,12) else 0)|(2 if u==4 else 0)|(4 if u==0x7c else 0)|
         (8 if u not in (0,4,0xfb) else 0) for a,u in zip(above,below)]
  boots=[above.index(0xfb) if 0xfb in above else 255,below.index(0xfb) if 0xfb in below else 255]
  arenas.append(dict(flags=flags,cabbages=[i for i,a in enumerate(above) if a==0x80],boots=boots))
  for layer in range(2):
   off=0x1800 if layer==0 else 0x1c00;tiles=[];ids={}
   def add(p):
    p=bytes(p)
    if p not in ids:ids[p]=len(tiles);tiles.append(list(p))
    return ids[p]
   pixels=[tile(st,off,x+6,y) for y in range(18) for x in range(20)]
   tilemap=list(map(add,pixels))
   stamps={n:list(map(add,p)) for n,p in [('floor',floor if not layer else [bytes(64)]*4),('hole',hole if not layer else under_hole),('cabbage',cabbage),('tunnel',tunnel),('trail',trail),('boots',boot_surface if not layer else boot_under),('maggie',maggie),('bud',bud),('sprout',sprout)]}
   glyphs=[]
   for ch in alphabet:
    p=[0]*8
    for row in FONT[ch]:p += [0]+[255 if row&(1<<(4-x)) else 0 for x in range(5)]+[0,0]
    glyphs.append(add(p))
   assert len(tiles)<=220
   scenes.append(dict(name=f'vs{stage+1:02d}_{"surface" if not layer else "underground"}',tiles=tiles,map=tilemap,stamps=stamps,glyphs=glyphs))
 # A dedicated UI scene uses the same glyph table interface.
 ui=dict(name='vs_ui',tiles=[[0]*64],map=[0]*360,stamps={},glyphs=[])
 for ch in alphabet:
  p=[0]*8
  for row in FONT[ch]:p += [0]+[255 if row&(1<<(4-x)) else 0 for x in range(5)]+[0,0]
  ui['glyphs'].append(len(ui['tiles']));ui['tiles'].append(p)
 scenes.append(ui)
 colors=sorted({c for p in sprite_tiles for c in p if c});assert len(colors)<=12,colors
 report=dict(source='Mole Mania DX v1.3, TGB Dual linked runtime',alphabet=alphabet,arenas=arenas,
             scenes=scenes,sprites=sprite_tiles,poses=poses,animation_groups=dict(extra_groups),cabbage_pose=cab_pose,hoe_rotations=rotations,hoe_dropped_pose=dropped,object_colors=colors)
 flags=sum((a['flags'] for a in arenas),[]);assert all(0<=f<16 for f in flags)
 packed=[flags[i]|flags[i+1]<<4 for i in range(0,len(flags),2)]
 (ROOT/'data/vs_rules.inc').write_text('/* Generated by tools/extract_vs.py. */\n'+c_array('vs_arena_flags_packed',packed)+'\n'+'\n'.join(c_array(n,sum((a[k] for a in arenas),[])) for n,k in [('vs_arena_cabbages','cabbages'),('vs_arena_boots','boots')]))
 (ROOT/'data/vs_assets.json').write_text(json.dumps(report,separators=(',',':'))+'\n')
 print('PASS',len(arenas),'original VS arenas,',len(sprite_tiles),'sprite tiles,',len(colors),'object colors')

if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('captures',type=Path);build(p.parse_args().captures)
