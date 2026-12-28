#!/usr/bin/env python3
"""Linked scrolling HUD, native READY hold, camera easing and raster bounds."""
import hashlib,json
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2];elf=root/'arcade/game-128k/DIGDUG-arcade-128k.elf'
rows=[];motion=[]
with launch(root/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
 s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(16)
 def prepare(phase,y,camera=None):
  s.run_to('ArcadeFrame');g=s.memory('arcade_game_state',54);g[0]=113;g[1]=y;g[5]=128;g[6]=0x32;g[19]=1
  s.write('arcade_game_state',g);s.write('arcade_intro',[0]);s.write('arcade_life',[phase,120,2,128])
  if camera is not None:s.write('arcade_camera_y',[camera])
  s.step_out();s.run_to('ProcessSprites');s.step_out()
  return s.memory('arcade_camera_y')[0]
 assert prepare(5,128,72)==8
 for _ in range(20):assert prepare(5,128)==8
 for target,y in ((48,128),(72,255),(8,0)):
  previous=s.memory('arcade_camera_y')[0]
  for _ in range(40):
   current=prepare(0,y);assert abs(current-previous)<=2
   assert min(previous,target)<=current<=max(previous,target)
   motion.append(dict(player_y=y,camera=current));previous=current
  assert current==target
 for camera in (*range(8,17),31,48,71,72):
  s.run_to('ProcessSprites');s.write('arcade_camera_y',[camera]);s.write('arcade_next_camera_y',[camera]);s.write('arcade_render_scene',[1]);s.step_out()
  lines=max(0,16-camera);starts=[]
  for line in range(lines):
   hud=s.run_to('dd_hud_scanline');starts.append(hud['cycle'])
   pixel=s.run_to('dd_hud_pixel0');assert pixel['regs'][22]==camera-8+line
   black=s.run_to('__vector_15');assert black['cycle']-pixel['cycle']==1408
  world=s.run_to('next_tile_line')
  assert all(b-a==1820 for a,b in zip(starts,starts[1:]))
  if starts:assert world['cycle']-starts[-1]==1820
  pixel=s.run_to('m13_rom_load_pixel0');top=max(16,camera)
  assert pixel['regs'][10]==200-lines and pixel['regs'][22]==top%8
  assert pixel['regs'][28]+256*pixel['regs'][29]==(s.symbols['vram']&65535)+top//8*28+1
  end=s.run_to('frame_end');last=camera+199
  assert end['regs'][10]==0 and end['regs'][22]==last%8
  assert end['regs'][28]+256*end['regs'][29]==(s.symbols['vram']&65535)+last//8*28
  assert last<=271
  rows.append(dict(camera=camera,hud_lines=lines,body_lines=200-lines,last_world_y=last))
  if camera in (8,12,16,48,72):
   s.run_to('ProcessSprites');s.write('arcade_camera_y',[camera]);s.write('arcade_next_camera_y',[camera]);s.step_out();s.snapshot(elf.parent/f'world-cuex-scrolling-hud-{camera}.json')
 assert s.memory('arcade_overruns')==s.memory('namco_underruns')==[0]
 result=dict(elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),camera_min=8,camera_max=72,viewport_height=200,gameplay_width=224,hud_width=256,ready_hold_fields_checked=21,camera_cases=rows,motion=motion,producer_overruns=0,sound_underruns=0,**s.stack_usage())
 (elf.parent/'cuex-scrolling-hud.json').write_text(json.dumps(result,indent=2)+'\n')
print('Scrolling HUD: PASS (READY hold, 2px easing, partial HUD raster, 200-line viewport and bottom alignment)')
