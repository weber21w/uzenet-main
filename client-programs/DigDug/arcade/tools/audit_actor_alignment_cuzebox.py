#!/usr/bin/env python3
"""Sample live normal walking lanes; distinguish world grid from artwork margins."""
import sys,json,hashlib
from pathlib import Path
r=Path(__file__).resolve().parents[2];sys.path.insert(0,str(r/'arcade/tools'))
from cuzebox_session import launch
elf=r/'arcade/game-128k/DIGDUG-arcade-128k.elf';rows=[];violations=[];counts={'player':0,'enemy':0}
with launch(r/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
 s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(540)
 for frame in range(480):
  s.run_to('ArcadeFrame')
  pad=[0x100,0x10,0x80,0x20][frame//120]
  s.write('joypad1_status_lo',list(pad.to_bytes(2,'little')));s.step_out()
  data=s.read_many([('arcade_game_state',54),('arcade_enemies',88),('arcade_camera_y',1),('arcade_next_camera_y',1),('arcade_life',4)])
  g=data['arcade_game_state'];enemies=data['arcade_enemies'];row={'frame':frame,'camera':data['arcade_camera_y'][0],'next_camera':data['arcade_next_camera_y'][0],'player':g[:7],'enemies':[]}
  if data['arcade_life'][0]==0 and not g[5]&128:
   direction=g[2]&15
   if direction in (0,2,4,6):
    off=((g[1]+16) if direction&2 else (g[0]-17))%8;counts['player']+=1
    if off:violations.append({'kind':'player','frame':frame,'native_xy':g[:2],'direction':direction,'off':off})
  for n in range(8):
   e=enemies[n*11:(n+1)*11]
   if e[0] in (0,1) and not e[2]&128:
    direction=e[9]&7;off=((e[4]+16) if direction&2 else (e[3]-17))%8;counts['enemy']+=1
    row['enemies'].append({'slot':n,'native_xy':e[3:5],'world_xy':[e[3]-17,e[4]+16],'direction':direction,'lane_offset':off})
    if off:violations.append({'kind':'enemy','frame':frame,**row['enemies'][-1]})
  rows.append(row)
 result={'elf_sha256':hashlib.sha256(elf.read_bytes()).hexdigest(),'frames':480,'walking_samples':counts,'off_grid_lane_samples':violations,'rows':rows}
 p=r/'arcade/game-128k/alignment-audit-iter113.json';p.write_text(json.dumps(result,indent=2)+'\n')
 print({k:v for k,v in result.items() if k!='rows'})
