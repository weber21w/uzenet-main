#!/usr/bin/env python3
"""Check real draw-call frame selection, restored art and rendered dirt/walk pairs."""
import hashlib,json,sys
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from validate_graphics_contract import array_values,asm_symbol_values
elf=root/'arcade/game-128k/DIGDUG-arcade-128k.elf';frames=array_values(root/'arcade/generated/game_sprite_frames.inc','sprite_frames')
art=asm_symbol_values(root/'arcade/generated/game_sprite_assets.s','sprite_tiles')
old=array_values(root/'data/graphics/maps/spritemaps.inc','sprite_frames');original=asm_symbol_values(root/'data/graphics/generated_assets.S','sprite_tiles')
for base in (0,26,52,65):
 for pose in range(4):
  for n in range(4):
   a=frames[(base+pose)*4+n];b=old[(base+pose)*4+n];assert a!=255
   assert art[a*32:a*32+32]==original[b*32:b*32+32]
 for pose in range(2):assert frames[(base+pose)*4:(base+pose+1)*4]!=frames[(base+pose+2)*4:(base+pose+3)*4]
rows=[]
with launch(root/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
 s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20)
 cases=[(d,flags,anim,0,0,((anim>>1)&1)+(0 if flags&16 else 2),'walking' if flags&16 else 'digging') for d in (0,2,4,6) for flags in (0,16) for anim in range(4)]
 for d in (0,2,4,6):
  for flags,crush,status,anim,pose,label in ((0,0,1,0,7,'crush'),(8,0,0,0,6,'shoot'),(0,2,0,0,4,'pump0'),(0,6,0,0,5,'pump1'),(128,0,0,0x1c,7,'death-crush'),(128,0,0,0x4c,8,'death-final'),(128,0,0,0x15,10,'death-spin')):
   cases.append((d,flags,anim,crush,status,pose,label))
 for d,flags,anim,crush,status,pose,label in cases:
  s.run_to('ProcessSprites');g=[0]*54;g[0]=113;g[1]=128;g[2]=g[3]=d;g[5]=flags;g[6]=anim;g[7]=1;g[19]=1;g[23]=crush;g[24]=status
  for name,data in [('arcade_game_state',g),('arcade_intro',[0]),('arcade_life',[0,0,2,0]),('arcade_progress',[0]*4),('arcade_fruit',[0]*5),('arcade_popup',[0]*5),('arcade_rock_popup',[0]*3),('arcade_enemies',[0]*88),('arcade_rocks',[96,255,0]*6),('arcade_render_scene',[1]),('arcade_camera_y',[48]),('arcade_next_camera_y',[48])]:s.write(name,data)
  regs=s.run_to('Actor');base={0:0,4:26,6:52,2:65}[d];assert regs['regs'][20]==base+pose,(d,flags,anim,label,regs['regs'][20],base+pose)
  assert s.memory('arcade_game_state',54)==g
  s.step_out();s.run_to('RestoreBackground');s.step_out()
  rows.append(dict(direction=d,flags=flags,animation=anim,state=label,frame=base+pose))
  if label in ('walking','digging') and anim in (0,2):s.snapshot(elf.parent/f'world-cuex-player-{d}-{label}-{anim}.json')
 assert s.memory('arcade_overruns')==s.memory('namco_underruns')==[0]
 result=dict(passed=True,elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),cases=len(rows),rows=rows,restored_tile_pixels_match_source=True,producer_overruns=0,sound_underruns=0,**s.stack_usage())
 (elf.parent/'cuex-player-dig-pose.json').write_text(json.dumps(result,indent=2)+'\n')
print('Player digging/walking: PASS',len(rows),'linked draw selections; cardinal pairs, special-state priority, exact restored source art')
