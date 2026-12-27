#!/usr/bin/env python3
"""Check eight real-time fields of crowded native actors, including a hook."""
import argparse,hashlib,json,sys
from pathlib import Path
from cuzebox_session import launch
from native_scene_oracle import SceneOracle
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from validate_mode13_blitter import EXT_TO_STD
from blitter_runner import fast_to_standard
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--elf',type=Path,default=root/'arcade/game-128k/DIGDUG-arcade-128k.elf')
parser.add_argument('--axis',choices=('both','horizontal','vertical'),default='both',
                    help='place enemies at fractional offsets on the selected axes')
parser.add_argument('--background',choices=('soil','tunnel','mixed'),default='soil',help='soil, empty tunnels, or alternating soil/tunnel cells')
args=parser.parse_args();elf=args.elf;rows=[];coverage=[]
suffix=('' if args.background=='soil' else '-'+args.background)+('' if args.axis=='both' else '-'+args.axis)
with launch(root/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
 s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20)
 oracle=SceneOracle();bg=s.read('FLASH',s.symbols['arcade_game_tiles'],4096);tiles={}
 backdrop=[140 if args.background=='tunnel' or (args.background=='mixed' and ((n//28+n%28)&1)) else 142 for n in range(1008)]
 def background_pixel(x,y):
  tile=backdrop[y//8*28+x//8]-128
  value=bg[tile*32+(y&7)*4+(x&7)//2]
  return (EXT_TO_STD[value]>>(4*(x&1)))&15
 for hook in (0,4):
  s.run_to('ArcadeFrame')
  g=[0]*54;g[0]=113;g[1]=176;g[5]=128;g[6]=0x32;g[7]=1;g[19]=1;g[18]=hook<<4
  s.write('arcade_game_state',g);s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,0]);s.write('arcade_fruit',[0]*5);s.write('arcade_popup',[0]*5);s.write('arcade_rock_popup',[0]*3);s.write('arcade_rocks',[96,255,0]*6)
  x0=16 if args.axis=='vertical' else 18
  y0=104 if args.axis=='horizontal' else 106
  boxes=[(x0+(n%4)*48,y0+(n//4)*48) for n in range(8)]
  enemies=[]
  for n,(x,y) in enumerate(boxes):enemies += [4 if hook==n+1 else 0,0,0,x+17,y-16,0,0,0,0,0,0]
  s.write('arcade_enemies',enemies);s.step_out()
  complete=[0]*8;visible=[0]*8;starts=[]
  for field in range(8):
   s.run_to('ProcessSprites');s.write('vram',backdrop)
   frame=s.memory('arcade_world_frame',2);first=frame[0]&7;starts.append(first)
   desc=oracle.descriptors(s.read('SRAM',0,4096),s.symbols);expected={}
   for at in range(0,len(desc),4):
    x,y,t,f=desc[at:at+4];y+=256 if f&8 else 0
    assert not f&128
    key=(bool(f&64),t)
    if key not in tiles:tiles[key]=fast_to_standard(s.read('FLASH',s.symbols['bonus_sprite_tiles' if f&64 else 'sprite_tiles']+t*32,32),EXT_TO_STD)
    data=tiles[key]
    for py in range(8):
     for px in range(8):
      sx=7-px if f&1 else px;sy=7-py if f&2 else py;c=(data[sy*4+sx//2]>>(4*(sx&1)))&15
      if c!=15:expected[x+px,y+py]=c
   s.step_out();m=s.read('SRAM',0,4096)*2
   def mem(name,n=0):return m[(s.symbols[name]&4095)+n]
   cells={}
   for n in range(mem('free_tile_index')):
    cell=mem('ram_tiles_restore',3*n)+256*mem('ram_tiles_restore',3*n+1)-(s.symbols['vram']&65535)
    cells[cell]=[mem('ram_tiles',32*n+k) for k in range(32)]
   def actual(x,y):
    cell=y//8*28+x//8
    if cell in cells:data=cells[cell]
    else:index=mem('vram',cell)-128;data=bg[index*32:(index+1)*32]
    return (EXT_TO_STD[data[(y&7)*4+(x&7)//2]]>>(4*(x&1)))&15
   matched=[];totals=[]
   for n,(x,y) in enumerate(boxes):
    pixels=[(px,py,c) for (px,py),c in expected.items() if x<=px<x+16 and y<=py<y+16 and (args.background=='soil' or c!=background_pixel(px,py))]
    count=sum(actual(px,py)==c for px,py,c in pixels);matched.append(count);totals.append(len(pixels))
    assert pixels
    complete[n]+=count==len(pixels);visible[n]+=count>0
   assert mem('arcade_overruns')==mem('namco_underruns')==0
   if hook:assert matched[hook-1]==totals[hook-1],('hook lost priority',field,matched)
   rows.append(dict(hook=hook,field=field,first=first,matched_pixels=matched,total_pixels=totals,ram_cells=mem('free_tile_index')))
  assert sorted(starts)==list(range(8)),starts
  assert all(complete),('starved enemy',hook,complete,visible)
  current=rows[-8:]
  complete_per_frame=[sum(a==b for a,b in zip(r['matched_pixels'],r['total_pixels'])) for r in current]
  def longest_hidden(n):
   run=longest=0
   for r in current*2: # Include runs crossing the rotation boundary.
    run=0 if r['matched_pixels'][n] else run+1
    longest=max(longest,run)
   return min(longest,8)
  summary=dict(hook=hook,complete_fields=complete,visible_fields=visible,
               complete_per_frame=complete_per_frame,
               longest_hidden_run=[longest_hidden(n) for n in range(8)])
  coverage.append(summary)
  print('Rotation PASS',summary,flush=True)
 # Capture the real stage surface, without injected terrain.
 s.write('arcade_requested_round',[1]);s.frames(20);s.run_to('RestoreBackground');s.step_out()
 surface=[205]*12+[143]*2+[205]*14
 if 'ArcadeEntryTerrain' in s.symbols and s.memory('arcade_intro')==[1] and s.memory('arcade_demo')[0]>113:
  surface=[205]*28 # Round1 entrance has not broken the surface yet.
 assert s.memory('vram',140)[112:140]==surface,'Surface tile or center shaft mapping changed'
 if args.axis=='both' and args.background=='soil':s.snapshot(elf.parent/'world-cuex-rotation-surface.json')
 result=dict(elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),fields=len(rows),axis=args.axis,background=args.background,surface_mapping_verified=True,rows=rows,coverage=coverage,producer_overruns=0,sound_underruns=0,**s.stack_usage())
 (elf.parent/f'cuex-enemy-rotation{suffix}.json').write_text(json.dumps(result,indent=2)+'\n');oracle.close()
