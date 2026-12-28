#!/usr/bin/env python3
"""Compare the actual admitted frame against an unlimited sprite pixel render."""
import argparse,hashlib,json,sys
from collections import Counter
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from validate_mode13_blitter import EXT_TO_STD
from blitter_runner import fast_to_standard
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--elf',type=Path,default=root/'arcade/game-128k/DIGDUG-arcade-128k.elf');p.add_argument('--output',type=Path,required=True);p.add_argument('--rounds',type=int,nargs='+',default=[1,4,8,12,15]);p.add_argument('--height',type=int,default=200);a=p.parse_args()
rows=[];sha=lambda x:hashlib.sha256(x.read_bytes()).hexdigest()
with launch(root/'../../../cuzebox-ex/cuzebox',a.elf.with_suffix('.uze'),a.elf) as s:
 s.mark_stack();s.boot_to_title()
 from native_scene_oracle import SceneOracle
 oracle=SceneOracle() if 'ArcadeBlitTile' in s.symbols else None
 bg=s.read('FLASH',s.symbols['arcade_game_tiles'],4096);tiles={}
 def tile(bank,index):
  key=(bank,index)
  if key not in tiles:tiles[key]=fast_to_standard(bytes(s.read('FLASH',s.symbols['bonus_sprite_tiles' if bank else 'sprite_tiles']+index*32,32)),EXT_TO_STD)
  return tiles[key]
 for rnd in a.rounds:
  for mode in ('natural','active'):
   s.write('arcade_requested_round',[rnd]);s.frames(20);s.run_to('ArcadeFrame')
   if mode=='active':
    s.write('arcade_intro',[0]);life=s.memory('arcade_life',4);life[:2]=[0,0];s.write('arcade_life',life)
    g=s.memory('arcade_game_state',54);g[5]&=~32;s.write('arcade_game_state',g)
   s.step_out();s.run_to('ProcessSprites')
   if oracle:
    desc=oracle.descriptors(s.read('SRAM',0,4096),s.symbols);count=len(desc)//4
   else:
    count=s.read_sram((s.symbols['ram_tiles']&4095)+1791,1)[0];desc=s.memory('sprites',count*4)
   vram=s.memory('vram',1008);cam=s.memory('arcade_camera_y')[0];enemies=s.memory('arcade_enemies',88)
   expected={};backgrounds=Counter();seen=set()
   for n in range(count):
    x,y,t,f=desc[4*n:4*n+4]
    if f&128:continue
    y+=256 if f&8 else 0
    if f&192 or not 80<=t<114:continue
    for cy in range(y//8,(y+7)//8+1):
     for cx in range(x//8,(x+7)//8+1):
      if 0<=cx<28 and 0<=cy<36 and (cx,cy) not in seen:
       backgrounds[vram[cy*28+cx]-128]+=1;seen.add((cx,cy))
   # Unlimited render, including static ROM overlays before moving sprites.
   for n in range(count):
    x,y,t,f=desc[4*n:4*n+4]
    if not f&128:continue
    y+=(t&128)*2;data=bg[(t&127)*32:((t&127)+1)*32]
    for py in range(8):
     for px in range(8):expected[x+px,y+py]=(EXT_TO_STD[data[py*4+px//2]]>>(4*(px&1)))&15
   for n in range(count):
    x,y,t,f=desc[4*n:4*n+4]
    if f&128:continue
    y+=256 if f&8 else 0;data=tile((f>>6)&3,t)
    for py in range(8):
     for px in range(8):
      sx=7-px if f&1 else px;sy=7-py if f&2 else py;c=(data[sy*4+sx//2]>>(4*(sx&1)))&15
      if c!=15:expected[x+px,y+py]=c
   s.step_out();m=s.read('SRAM',0,4096)
   def memory(name,n=0):return m[(s.symbols[name]+n)&4095]
   cells={}
   used=memory('free_tile_index')
   for n in range(used):
    at=memory('ram_tiles_restore',3*n)+256*memory('ram_tiles_restore',3*n+1);cell=(at-(s.symbols['vram']&65535))
    cells[cell]=[memory('ram_tiles',32*n+i) for i in range(32)]
   def actual(x,y):
    cell=y//8*28+x//8
    if cell in cells:data=cells[cell]
    else:index=memory('vram',cell)-128;data=bg[index*32:(index+1)*32]
    return (EXT_TO_STD[data[(y&7)*4+(x&7)//2]]>>(4*(x&1)))&15
   wrong=[(x,y) for (x,y),c in expected.items() if 0<=x<224 and cam<=y<cam+a.height and actual(x,y)!=c]
   bodies=[]
   for n in range(8):
    e=enemies[n*11:n*11+11];x,y=e[3]-17,e[4]+16
    if e[8]==0x32 or e[2]&128 or not (0<=x<224 and y<cam+a.height and y+16>cam):continue
    missing=sum(x<=px<x+16 and y<=py<y+16 for px,py in wrong)
    bodies.append(dict(slot=n,missing_pixels=missing))
   row=dict(round=rnd,mode=mode,life_phase=memory('arcade_life'),life_timer=memory('arcade_life',1),background_cells=dict(backgrounds),ram_cells=used,rom_rock_cells=sum(desc[4*n+3]&128!=0 for n in range(count)),missing_pixels=len(wrong),enemies=bodies,sync_phase=memory('sync_phase'),sync_pulse=memory('sync_pulse'))
   assert not row['sync_phase'] or row['sync_pulse']>253-memory('first_render_line')
   assert memory('arcade_overruns')==memory('namco_underruns')==0,('health',memory('arcade_overruns'),memory('namco_underruns'))
   rows.append(row);print(row,flush=True)
   if rnd==1:
    s.snapshot(a.output.with_name(a.output.stem+'-'+mode+'.snapshot.json'))
 result=dict(elf_sha256=sha(a.elf),uze_sha256=sha(a.elf.with_suffix('.uze')),rows=rows,producer_overruns=0,sound_underruns=0,**s.stack_usage())
 a.output.write_text(json.dumps(result,indent=2)+'\n')
 if oracle:oracle.close()
