#!/usr/bin/env python3
"""Capture original Quest gameplay using the user's private DX ROM/core."""
import argparse,json
from pathlib import Path
from tgb_reference import LinkedReference
from extract_first_room import gbc_palette_color
from extract_vs import state as decode_state

def player_frame(raw):
 # Quest rotates OAM slots and adds underground trail pieces. Select its
 # palette and locate the 2x2 body quad instead of assuming four fixed slots.
 b=raw[:len(raw)//2];v=b[41048:57432];pal=b[58899:59027][64:]
 o=b[57560:57720];entries=[(i,*o[i:i+4]) for i in range(0,160,4) if 1<=o[i]<160 and 1<=o[i+1]<168 and not(o[i+3]&7)]
 if not 4<=len(entries)<=8:return None
 positions={(e[2]-8,e[1]-16) for e in entries}
 quads=[(x,y) for x,y in positions if all((x+dx,y+dy) in positions for dx,dy in [(0,0),(8,0),(0,8),(8,8)])]
 if len(quads)!=1:return None
 worldx,worldy=quads[0]
 pieces=[];image={}
 for i,y,x,t,a in reversed(entries):
  off=t*16+(8192 if a&8 else 0)
  pixels=[];dx=x-8-worldx;dy=y-16-worldy
  for yy in range(8):
   sy=7-yy if a&64 else yy;lo,hi=v[off+sy*2:off+sy*2+2]
   for xx in range(8):
    sx=xx if a&32 else 7-xx;c=((lo>>sx)&1)|(((hi>>sx)&1)<<1)
    color=(gbc_palette_color(pal,a&7,c) or 1) if c else 0;pixels.append(color)
    if color:image[dx+xx,dy+yy]=color
  pieces.append(dict(x=dx,y=dy,pixels=pixels))
 # Keep the 16x16 body in its existing four native slots. Detached dirt
 # particles are a separate visual effect and are not body animation frames.
 body=[image.get((x,y),0) for y in range(16) for x in range(16)]
 return body,bytes(body),worldx,worldy

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--out',type=Path,default=Path('build/quest-reference'))
 p.add_argument('--core',default='build/research/tgbdual/tgbdual_libretro.dll')
 p.add_argument('--rom',default='build/research/mole_mania_dx.gbc')
 p.add_argument('--from-state',type=Path)
 p.add_argument('--movement',action='store_true')
 a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True)
 with LinkedReference(a.core,a.rom) as g:
  def snap(name):
   state=g.state();(a.out/(name+'.state')).write_bytes(state);g.image(a.out/(name+'.png'))
   b=state[:len(state)//2];o=b[57560:57720]
   print(name,'OAM',list(o[:16]),flush=True)
  def tap(key,settle):g.run(5,key);g.run(settle)
  if a.from_state:g.restore(a.from_state)
  else:
   g.run(240);tap(8,240);snap('mode')
   tap(256,240);snap('files');tap(256,600);snap('intro')
   for _ in range(44):tap(256,150)
   g.run(60);snap('start')
  if a.movement:
   # Place the idle actor in an open corridor to sample all directions.
   # This is an animation reference, not a complete original-game replay.
   g.run(80);seed=bytearray(g.state());seed[8280+0x223]=64;seed[8280+0x227]=40;g.restore(seed);g.run(4)
   surface=g.state();g.image(a.out/'movement-surface.png')
   tap(256,120);under=g.state();g.image(a.out/'movement-under.png')
   frames={}
   for layer,seed in [('surface',surface),('under',under)]:
    for direction,key in [('up',16),('down',32),('left',64),('right',128)]:
     g.restore(seed);g.run(60);unique=[];keys=[];trace=[]
     for tick in range(40):
      g.run(1,key if tick<8 else 0);raw=g.state();frame=player_frame(raw)
      if not frame:continue
      pose,keyed,x,y=frame
      if keyed not in keys:keys.append(keyed);unique.append(pose)
      trace.append([tick,x,y,keys.index(keyed)])
     g.run(80);idle=player_frame(g.state())
     if not idle:
      snap('bad-'+layer+'-'+direction)
      raise ValueError('missing 16x16 idle player: '+layer+' '+direction)
     frames[layer+'_'+direction]=dict(poses=unique,idle=idle[0],trace=trace)
     print(layer,direction,'poses',len(unique),flush=True)
     (a.out/'movement.json').write_text(json.dumps(dict(source='original linked DX Quest capture; corridor placement edited for animation sampling',frames=frames),indent=2)+'\n')
   (a.out/'movement.json').write_text(json.dumps(dict(source='original linked DX Quest capture',frames=frames),indent=2)+'\n')

if __name__=='__main__':main()
