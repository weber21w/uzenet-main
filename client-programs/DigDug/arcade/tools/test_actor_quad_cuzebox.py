#!/usr/bin/env python3
"""Compare the linked four-tile Actor with frozen C120, including ABI/edges."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import json,hashlib,random
from cuzebox_session import launch
ROOT=Path(__file__).resolve().parents[2];BUILD=ROOT/'arcade/game-128k'
ELF=BUILD/'DIGDUG-arcade-128k.elf';OLD=BUILD/'DIGDUG-arcade-128k-iter120.elf'
rng=random.Random(121)
cases=[dict(x=50,y=106,frame=f,camera=8,used=0,closed=0) for f in range(116)]
for x,y in [(-32768,65535),(-17,104),(-8,106),(-7,106),(-1,104),(0,0),(0,8),(0,15),(2,16),(208,272),(215,279),(216,280),(223,287),(224,288),(255,65530),(32767,65535)]:
 for camera in (8,72):
  for closed in (0,1):
   cases.append(dict(x=x,y=y,frame=rng.randrange(116),camera=camera,used=rng.choice([0,55,61,62,63]),closed=closed))
def check(elf):
 result=[]
 with launch(ROOT/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
  signature=hashlib.sha256(elf.read_bytes()).hexdigest()
  s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20)
  s.run_to('ArcadeFrame')
  g=s.memory('arcade_game_state',54);g[19]=1;s.write('arcade_game_state',g)
  s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,0]);s.step_out()
  areas=[('vram',1008),('ram_tiles',63*32),('ram_tiles_restore',63*3),('free_tile_index',1),('arcade_draw_closed',1)]
  for case in cases:
   before=s.run_to('Actor');s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
   original=s.read_many([('vram',1008),('sync_phase',1),('arcade_camera_y',1)])
   for name,data in [('vram',[142]*1008),('ram_tiles',[165]*(63*32)),('ram_tiles_restore',[90]*(63*3)),('free_tile_index',[case['used']]),('arcade_draw_closed',[case['closed']]),('sync_phase',[0]),('arcade_camera_y',[case['camera']])]:s.write(name,data)
   for reg,val in {24:case['x']&255,25:(case['x']>>8)&255,22:case['y']&255,23:case['y']>>8,20:case['frame']}.items():s.command(f'WRITE_REG R{reg} {val}')
   start=s.command('READ_REGS');after=s.step_out()
   assert after['regs'][1]==0 and all(after['regs'][r]==start['regs'][r] for r in [*range(2,18),28,29]),('Actor ABI',case)
   actual=s.read_many(areas)
   result.append(dict(case=case,state_sha256=hashlib.sha256(json.dumps(actual,sort_keys=True).encode()).hexdigest(),cycles=(after['cycle']-start['cycle'])&0xffffffff))
   for name,data in original.items():s.write(name,data)
   s.write('free_tile_index',[0]);s.write('arcade_draw_closed',[1]);s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
  assert hashlib.sha256(elf.read_bytes()).hexdigest()==signature
 return result
with ThreadPoolExecutor(max_workers=2) as pool:
 old_job=pool.submit(check,OLD);new_job=pool.submit(check,ELF)
 old=old_job.result();new=new_job.result()
for a,b in zip(old,new):
 assert a['case']==b['case'] and a['state_sha256']==b['state_sha256'],('Actor pixels/map/restore mismatch',a,b)
 b['baseline_cycles']=a['cycles'];b['cycles_saved']=a['cycles']-b['cycles']
report=dict(passed=True,elf_sha256=hashlib.sha256(ELF.read_bytes()).hexdigest(),baseline_elf_sha256=hashlib.sha256(OLD.read_bytes()).hexdigest(),cases=len(cases),ABI=True,rows=new,
            scope='IRQs/deadline disabled only for isolated Actor comparison. Full63-cell pixel/map/restore state,116 ordinary frames, signed-X/uint16-Y/viewport/capacity/closed edges. Real-time timing guards tested separately.')
(BUILD/'cuex-actor-quad.json').write_text(json.dumps(report,indent=2)+'\n')
normal=[r['cycles_saved'] for r in new[:116]]
print('Actor quad: PASS',len(cases),'linked pixel/restore/ABI cases; normal frame savings',min(normal),'..',max(normal),'cycles')
