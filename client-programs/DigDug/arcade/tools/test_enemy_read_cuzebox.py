#!/usr/bin/env python3
"""Compare the linked hand terrain reader with the frozen assembly baseline."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import json,hashlib,random
from cuzebox_session import launch
ROOT=Path(__file__).resolve().parents[2];B=ROOT/'arcade/game-128k'
NEW=B/'DIGDUG-arcade-128k.elf';OLD=B/'DIGDUG-arcade-128k-iter124.elf'
rng=random.Random(125)
addresses=[0x8000+col*32+row for col in (0,1,2,15,29,30,31) for row in range(32)]
addresses += [0x8000+rng.randrange(1024) for _ in range(128)]
addresses += [0,0x7fff,0x8400,0xffff]+[rng.randrange(65536) for _ in range(32)]
def check(elf):
 rows=[]
 with launch(ROOT/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
  signature=hashlib.sha256(elf.read_bytes()).hexdigest()
  s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20);s.run_to('ArcadeFrame')
  s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,128]);s.write('arcade_progress',[128,0,104,16]);s.write('arcade_rocks',[96,255,0]*6)
  state=s.memory('arcade_game_state',54);state[5]&=127;state[19]=0;s.write('arcade_game_state',state);s.step_out()
  codes=s.read('FLASH',s.symbols['arcade_tile_codes'],128)
  def reference(address,terrain):
   offset=address-0x8000
   if not 0<=offset<1024:return 0
   column,row=offset//32,offset&31
   if (column<2 or column>=30) and not 2<=row<=29:return 0
   if column>=30:return 12
   at=(row+2)*28+29-column if column>=2 else (34+column)*28+29-row
   return codes[terrain[at]&127]
  for index,address in enumerate(addresses):
   before=s.run_to('Read');s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
   original=s.memory('vram',1024)
   natural=reference(before['regs'][24]+256*before['regs'][25],original)
   terrain=[(n*37+index*73+19)&255 for n in range(1024)]
   s.write('vram',terrain)
   s.command(f'WRITE_REG R24 {address&255}');s.command(f'WRITE_REG R25 {address>>8}')
   start=s.command('READ_REGS');after=s.step_out()
   expected=reference(address,terrain)
   assert after['regs'][24]==expected,('Read result',address,after['regs'][24],expected)
   assert after['regs'][1]==0 and all(after['regs'][r]==start['regs'][r] for r in [*range(2,18),28,29]),('Read ABI',address)
   assert s.memory('vram',1024)==terrain,('Read changed terrain',address)
   rows.append(dict(address=address,result=expected,cycles=(after['cycle']-start['cycle'])&0xffffffff))
   s.write('vram',original);s.command(f'WRITE_REG R24 {natural}');s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
  assert hashlib.sha256(elf.read_bytes()).hexdigest()==signature
 return rows
with ThreadPoolExecutor(max_workers=2) as pool:
 old_job=pool.submit(check,OLD);new_job=pool.submit(check,NEW);old=old_job.result();new=new_job.result()
for a,b in zip(old,new):
 assert a['address']==b['address'] and a['result']==b['result']
 b['baseline_cycles']=a['cycles'];b['cycles_saved']=a['cycles']-b['cycles']
common=[r['cycles_saved'] for r in new if 0x8040<=r['address']<0x83c0]
result=dict(passed=True,elf_sha256=hashlib.sha256(NEW.read_bytes()).hexdigest(),baseline_elf_sha256=hashlib.sha256(OLD.read_bytes()).hexdigest(),cases=len(new),ABI=True,read_only=True,interior_cycles_saved=[min(common),max(common)],rows=new)
(B/'cuex-enemy-read.json').write_text(json.dumps(result,indent=2)+'\n')
print('Enemy terrain read: PASS',len(new),'linked original/new value/ABI/read-only cases; interior saves',min(common),'..',max(common),'cycles')
