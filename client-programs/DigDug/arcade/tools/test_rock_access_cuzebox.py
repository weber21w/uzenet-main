#!/usr/bin/env python3
"""Compare linked RockX against frozen C123 for packed states, spawn/ABI/cycles."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import hashlib,json,random
from cuzebox_session import launch
ROOT=Path(__file__).resolve().parents[2];BUILD=ROOT/'arcade/game-128k'
ELF=BUILD/'DIGDUG-arcade-128k.elf';OLD=BUILD/'DIGDUG-arcade-128k-iter123.elf'
rng=random.Random(124)
cases=[dict(slot=slot,packed_y=y,flags=flags,timer=t,round=r) for slot in (1,6) for y in (0,96) for flags in (0,16,32,128,255) for t in (0,4) for r in (1,255)]
cases += [dict(slot=slot,packed_y=96,flags=0,timer=0,round=16) for slot in (0,2,3,4,5,7,255)]
cases += [dict(slot=rng.randrange(1,7),packed_y=rng.randrange(256),flags=rng.randrange(256),timer=rng.randrange(256),round=rng.randrange(256)) for _ in range(48)]
def check(elf):
 rows=[]
 with launch(ROOT/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
  s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20)
  spawn=s.read('FLASH',s.symbols['arcade_round_rocks'],120)
  def result(slot,rocks,round):
   if not 1<=slot<=6:return 0
   y,flags,timer=rocks[(slot-1)*3:slot*3]
   if flags&16 or (not y&248 and flags&128 and timer<4):return 0
   r=(round&3)+12 if round>=16 else round
   raw=spawn[(r-1 if r else 0)*8+slot]
   return ((raw<<4)+1)&255 if raw else 0
  for c in cases:
   before=s.run_to('ArcadeRockX');s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
   original=s.read_many([('arcade_rocks',18),('arcade_game_state',54)])
   natural=result(before['regs'][24],original['arcade_rocks'],original['arcade_game_state'][7])
   rocks=original['arcade_rocks'][:]
   if 1<=c['slot']<=6:rocks[(c['slot']-1)*3:c['slot']*3]=[c['packed_y'],c['flags'],c['timer']]
   state=original['arcade_game_state'][:];state[7]=c['round']
   s.write('arcade_rocks',rocks);s.write('arcade_game_state',state)
   s.command(f'WRITE_REG R24 {c["slot"]}')
   start=s.command('READ_REGS');after=s.step_out()
   expected=result(c['slot'],rocks,c['round'])
   assert after['regs'][24]==expected,('RockX result',c,after['regs'][24],expected)
   assert after['regs'][1]==0 and all(after['regs'][r]==start['regs'][r] for r in [*range(2,18),28,29]),('RockX ABI',c)
   unchanged=s.read_many([('arcade_rocks',18),('arcade_game_state',54)])
   assert unchanged=={'arcade_rocks':rocks,'arcade_game_state':state},('RockX state writes',c)
   rows.append(dict(case=c,result=expected,cycles=(after['cycle']-start['cycle'])&0xffffffff))
   for name,data in original.items():s.write(name,data)
   s.command(f'WRITE_REG R24 {natural}')
   s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
 return rows
with ThreadPoolExecutor(max_workers=2) as pool:
 a=pool.submit(check,OLD);b=pool.submit(check,ELF);old=a.result();new=b.result()
for a,b in zip(old,new):
 assert a['case']==b['case'] and a['result']==b['result']
 b['baseline_cycles']=a['cycles'];b['cycles_saved']=a['cycles']-b['cycles']
d=dict(passed=True,elf_sha256=hashlib.sha256(ELF.read_bytes()).hexdigest(),baseline_elf_sha256=hashlib.sha256(OLD.read_bytes()).hexdigest(),cases=len(cases),ABI=True,rows=new)
(BUILD/'cuex-rock-access.json').write_text(json.dumps(d,indent=2)+'\n')
print('Linked rock access: PASS',len(cases),'original-C/new values, state, ABI and cycle cases;',min(r['cycles_saved'] for r in new),'..',max(r['cycles_saved'] for r in new),'cycles saved')
