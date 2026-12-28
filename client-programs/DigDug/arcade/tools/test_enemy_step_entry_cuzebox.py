#!/usr/bin/env python3
"""Compare movement-entry paths with frozen129 using inactive actors."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import json,hashlib
from cuzebox_session import launch
R=Path(__file__).resolve().parents[2];B=R/'arcade/game-128k';NEW=B/'DIGDUG-arcade-128k.elf';OLD=B/'DIGDUG-arcade-128k-iter129.elf'
def check(elf):
 rows=[]
 with launch(R/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
  s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20);s.run_to('ArcadeFrame')
  s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,128]);s.write('arcade_progress',[128,0,104,16]);s.write('arcade_rocks',[96,255,0]*6)
  state=s.memory('arcade_game_state',54);state[5]&=127;state[19]=0;s.write('arcade_game_state',state);s.step_out()
  for state in range(256):
   before=s.run_to('ArcadeEnemyStep');s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
   saved=s.read('SRAM',0,4096);n=before['regs'][24];assert 0<=n<8
   g=[(state*73+i*19)&255 for i in range(54)];g[5]=128;g[7]=1;g[18]=((n+1 if state&1 else 0)<<4)|3
   actors=[(state*31+i*37)&255 for i in range(88)];actors[n*11]=state;actors[n*11+2]|=128;actors[n*11+5]=16
   s.write('arcade_game_state',g);s.write('arcade_enemies',actors)
   start=s.command('READ_REGS');after=s.step_out()
   assert after['regs'][1]==0 and all(after['regs'][r]==start['regs'][r] for r in [*range(2,18),28,29]),('ABI',state)
   rows.append(dict(state=state,slot=n,globals=s.memory('arcade_game_state',54),actors=s.memory('arcade_enemies',88),cycles=(after['cycle']-start['cycle'])&0xffffffff))
   # Both runs omit this natural movement update. Restoring SRAM also undoes
   # injected presentation writes; the caller resumes normally at its return.
   s.write_sram(0,saved)
   s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
 return rows
with ThreadPoolExecutor(max_workers=2) as p:
 a=p.submit(check,OLD);b=p.submit(check,NEW);old=a.result();new=b.result()
for x,y in zip(old,new):
 assert all(x[k]==y[k] for k in ('state','slot','globals','actors')),('Update mismatch',x,y)
 y['baseline_cycles']=x['cycles'];y['cycles_saved']=x['cycles']-y['cycles']
saved=[r['cycles_saved'] for r in new]
d=dict(passed=True,elf_sha256=hashlib.sha256(NEW.read_bytes()).hexdigest(),baseline_elf_sha256=hashlib.sha256(OLD.read_bytes()).hexdigest(),emulator_sha256=hashlib.sha256((R/'../../../cuzebox-ex/cuzebox').read_bytes()).hexdigest(),cases=len(new),ABI=True,cycles_saved=[min(saved),max(saved)],scope='IRQs disabled; all state bytes, inactive movement/ghost actors and deflation flags2=16; exact actor/global writes and ABI. Full movement/deflation tested by original-ROM gameplay/combat suites.',rows=new)
(B/'cuex-enemy-step-entry.json').write_text(json.dumps(d,indent=2)+'\n');print('Enemy step entry: PASS',len(new),'old/new cases; cycles saved',min(saved),'..',max(saved))
