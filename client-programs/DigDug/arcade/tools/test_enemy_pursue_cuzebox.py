#!/usr/bin/env python3
"""Compare linked pursuit with frozen126 and independent selection/terrain rules."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import json,hashlib,random
from cuzebox_session import launch
ROOT=Path(__file__).resolve().parents[2];B=ROOT/'arcade/game-128k'
NEW=B/'DIGDUG-arcade-128k.elf';OLD=B/'DIGDUG-arcade-128k-iter126.elf'
rng=random.Random(127)
cases=[(x,y,d) for x,y in ((0,0),(1,8),(17,32),(113,128),(209,224),(255,255)) for d in range(8)]
cases += [(rng.randrange(256),rng.randrange(256),rng.randrange(256)) for _ in range(152)]
def check(elf):
 rows=[]
 with launch(ROOT/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
  signature=hashlib.sha256(elf.read_bytes()).hexdigest()
  s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20);s.run_to('ArcadeFrame')
  s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,128]);s.write('arcade_progress',[128,0,104,16]);s.write('arcade_rocks',[96,255,0]*6)
  state=s.memory('arcade_game_state',54);state[5]&=127;state[19]=0;s.write('arcade_game_state',state);s.step_out()
  codes=s.read('FLASH',s.symbols['arcade_tile_codes'],128)
  def tile(address,terrain):
   offset=address-0x8000
   if not 0<=offset<1024:return 0
   column,row=offset//32,offset&31
   if (column<2 or column>=30) and not 2<=row<=29:return 0
   if column>=30:return 12
   at=(row+2)*28+29-column if column>=2 else (34+column)*28+29-row
   return codes[terrain[at]&127]
  def reference(x,y,d,escape,terrain):
   a=0x83a0-(((x-17)&255)>>3)*32+(y>>3);d&=7
   if d==4 and escape&1:return 0
   offsets={0:(0,-32,-1,-33),2:(-32,-31,-64,-63),4:(1,-31,2,-30)}.get(d,(0,1,32,33))
   accepted={12,140,126,2,3,142,143} if d in (0,4) else {12,140,126,8,9,141}
   return int(all(tile((a+offset)&65535,terrain) in accepted for offset in offsets))
  def pursuit(actor,vertical,state,terrain):
   updated=actor[:];pos=actor[4 if vertical else 3];target=state[1 if vertical else 0]
   if not actor[0]&1:
    if state[35]&1:target=8 if vertical else 0
    if target==pos:return 0,updated
   direction=(4 if target>=pos else 0) if vertical else (2 if target>=pos else 6)
   updated[10]=direction
   if ((actor[9]+4)&7)==direction:return 0,updated
   return reference(actor[3],actor[4],direction,state[35],terrain),updated
  for index,(x,y,direction) in enumerate(cases):
   before=s.run_to('Pursue');s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
   original=s.memory('vram',1024);state=s.memory('arcade_game_state',54);enemies=s.memory('arcade_enemies',88)
   pointer=before['regs'][24]+256*before['regs'][25];at=pointer-(s.symbols['arcade_enemies']&65535);assert at%11==0 and 0<=at<88
   natural,natural_actor=pursuit(enemies[at:at+11],before['regs'][22],state,original)
   terrain=([140]*1024 if index%3==0 else [(n*37+index*73+19)&255 for n in range(1024)])
   changed=state[:];changed[0]=(index*73)&255;changed[1]=(index*137)&255;changed[35]=(index//4)&1
   axis=0 if index%4<2 else (255 if index%3==0 else 1)
   actor=enemies[at:at+11];actor[0]=index&1;actor[3]=x;actor[4]=y;actor[9]=direction;actor[10]=143
   trial=enemies[:];trial[at:at+11]=actor
   s.write('vram',terrain);s.write('arcade_game_state',changed);s.write('arcade_enemies',trial)
   s.command(f'WRITE_REG R22 {axis}')
   start=s.command('READ_REGS');after=s.step_out();expected,wanted=pursuit(actor,axis,changed,terrain)
   assert after['regs'][24]==expected,('Pursue',index,after['regs'][24],expected)
   trial[at:at+11]=wanted;assert s.memory('arcade_enemies',88)==trial
   assert s.memory('arcade_game_state',54)==changed and s.memory('vram',1024)==terrain
   assert after['regs'][1]==0 and all(after['regs'][r]==start['regs'][r] for r in [*range(2,18),28,29]),('Pursue ABI',index)
   rows.append(dict(x=x,y=y,direction=direction,vertical=axis,result=expected,cycles=(after['cycle']-start['cycle'])&0xffffffff))
   enemies[at:at+11]=natural_actor
   s.write('vram',original);s.write('arcade_game_state',state);s.write('arcade_enemies',enemies)
   s.command(f'WRITE_REG R24 {natural}');s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
  assert hashlib.sha256(elf.read_bytes()).hexdigest()==signature
 return rows
with ThreadPoolExecutor(max_workers=2) as pool:
 old_job=pool.submit(check,OLD);new_job=pool.submit(check,NEW);old=old_job.result();new=new_job.result()
for a,b in zip(old,new):
 assert (a['x'],a['y'],a['direction'],a['result'])==(b['x'],b['y'],b['direction'],b['result'])
 b['baseline_cycles']=a['cycles'];b['cycles_saved']=a['cycles']-b['cycles']
savings=[r['cycles_saved'] for r in new]
result=dict(passed=True,elf_sha256=hashlib.sha256(NEW.read_bytes()).hexdigest(),baseline_elf_sha256=hashlib.sha256(OLD.read_bytes()).hexdigest(),cases=len(new),ABI=True,read_only=True,cycles_saved=[min(savings),max(savings)],rows=new)
(B/'cuex-enemy-pursue.json').write_text(json.dumps(result,indent=2)+'\n')
print('Enemy pursuit: PASS',len(new),'linked old/new cases; cycles saved',min(savings),'..',max(savings))
