#!/usr/bin/env python3
"""Capture real round1 entrance scanout at walk, turn, dig and restored-start checkpoints."""
import hashlib,json
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2];elf=root/'arcade/game-128k/DIGDUG-arcade-128k.elf';captures=[]
with launch(root/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
 s.boot_to_title();s.write('arcade_requested_round',[1]);s.run_to('ArcadeIntroStart');s.step_out()
 wanted={'walk','turn','dig','finish'}
 for field in range(400):
  s.run_to('ProcessSprites');s.step_out();x,y,phase=s.memory('arcade_demo',3)
  label='walk' if x>160 else 'turn' if x==113 and y<20 else 'dig' if 60<=y<=70 else 'finish' if y==128 else None
  if label in wanted:
   snapshot=elf.parent/f'world-cuex-entry-{label}.json';s.snapshot(snapshot)
   s.run_to('frame_end');s.frames(2);s.command('SCREENSHOT_SETTINGS PRESET WIDTH256');s.command('SCREENSHOT_CAPTURE');s.command(f'SCREENSHOT /tmp/dd111-entry-{label}.png')
   captures.append(dict(stage=label,native_draw_x=x,native_draw_y=y,world_x=x-17,world_y=y+16,camera=s.memory('arcade_camera_y')[0],screenshot_native_draw_xy=s.memory('arcade_demo',2),snapshot=snapshot.name))
   wanted.remove(label)
  if not wanted:break
  s.run_to('ArcadeFrame')
 assert not wanted
 assert s.memory('arcade_overruns')==s.memory('namco_underruns')==[0]
 report=dict(passed=True,elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),captures=captures,normal_scanout=True,producer_overruns=0,sound_underruns=0)
 (elf.parent/'cuex-entry-captures.json').write_text(json.dumps(report,indent=2)+'\n')
print('Entrance captures: PASS',captures)
