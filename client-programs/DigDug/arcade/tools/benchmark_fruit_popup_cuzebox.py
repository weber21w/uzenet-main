#!/usr/bin/env python3
"""Measure DrawScene for native fruit points against the former digit renderer."""
import argparse,hashlib,json
from pathlib import Path
from cuzebox_session import launch
from native_scene_oracle import current_descriptors
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--elf',type=Path,default=ROOT/'arcade/game-128k/DIGDUG-arcade-128k.elf')
p.add_argument('--baseline',type=Path,default=ROOT/'arcade/game-128k/DIGDUG-arcade-128k-iter87.elf')
p.add_argument('--emulator',type=Path,default=ROOT/'../../../cuzebox-ex/cuzebox');a=p.parse_args()
rounds=(1,2,3,4,6,8,10,12,14,16,18)
def check(elf):
 result=dict(elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),cases=[])
 with launch(a.emulator,elf.with_suffix('.uze'),elf) as s:
  s.boot_to_title();s.command('SET_INPUT 0 0 1200');s.write('arcade_requested_round',[1]);s.frames(16);s.run_to('ArcadeFrame')
  s.write('arcade_intro',[0]);g=[0]*54;g[1]=128;g[2]=g[3]=2;g[5]=128;g[6]=0x32;g[7]=1;g[19]=1
  s.write('arcade_game_state',g);s.write('arcade_life',[0,0,2,0]);s.write('arcade_progress',[128,0,104,16]);s.write('arcade_rocks',[96,255,0]*6)
  enemies=[0]*88
  for n in range(8):enemies[n*11+2]=128;enemies[n*11+8]=0x32
  s.write('arcade_enemies',enemies);s.write('arcade_fruit',[3,0,0,68,64])
  for stage in rounds:
   s.write_sram(s.symbols['arcade_game_state']-0x800000+7,[stage]);s.run_to('DrawScene')
   registers=s.command('READ_REGS');s.command(f'WRITE_MEM IO 95 {registers["sreg"]&127}')
   before=s.command('READ_REGS');after=s.step_out();assert after['regs'][1]==0
   count=len(current_descriptors(s))//4
   result['cases'].append(dict(round=stage,cycles=(after['cycle']-before['cycle'])&0xffffffff,sprites=count))
   s.command(f'WRITE_MEM IO 95 {after["sreg"]|(registers["sreg"]&128)}');s.run_to('ArcadeFrame')
 return result
result=check(a.elf);result['baseline']=check(a.baseline)
for old,new in zip(result['baseline']['cases'],result['cases']):
 assert old['round']==new['round'] and old['cycles']>new['cycles'],(old,new)
 new.update(baseline_cycles=old['cycles'],cycles_saved=old['cycles']-new['cycles'])
result.update(passed=True,scope='Isolated DrawScene with IRQs disabled, only fruit points visible; new native art intentionally replaces old digits; compositor cost excluded',emulator_sha256=hashlib.sha256(a.emulator.read_bytes()).hexdigest())
(a.elf.parent/'cuex-fruit-popup-timing.json').write_text(json.dumps(result,indent=2)+'\n')
print('Fruit DrawScene timing: PASS',[(r['round'],r['baseline_cycles'],r['cycles']) for r in result['cases']])
