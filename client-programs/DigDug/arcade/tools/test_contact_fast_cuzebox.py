#!/usr/bin/env python3
"""Linked C108/assembly contact and flame results, full state/ABI and isolated cycles."""
import hashlib,json
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2];build=root/'arcade/game-128k';elf=build/'DIGDUG-arcade-128k.elf'
probes=[]
# Every state mask, each target slot, strict-radius edges, opposite screen
# edges, dead/invulnerable player and multiple simultaneous contacts.
for state in range(256):probes.append(('contact',128,128,128,128,state,0,0,0,False))
for slot in range(8):
 for dx,dy in ((0,0),(9,0),(10,0),(0,9),(0,10),(5,4),(5,5),(-9,0)):
  probes.append(('contact',128,128,128+dx,128+dy,0,slot,0,0,False))
for px,py,ex,ey in ((0,0,255,255),(255,255,0,0),(0,255,0,246),(255,0,246,0)):
 probes.append(('contact',px,py,ex,ey,0,0,0,0,False))
for cause in (0,1,2,127,128,255):
 for dead in (0,128):probes.append(('contact',128,128,128,128,1,7,cause,dead,False))
probes.append(('contact',128,128,128,128,0,7,0,0,True))
for dx in (-255,-11,-10,0,10,11,255):
 for dy in (-11,-10,0,10,11):
  px=255 if dx<0 else 0 if dx>127 else 128;ex=px+dx
  if not 0<=ex<=255:continue
  probes.append(('fire',px,128,ex,128+dy,0,0,0,0,False))
for cause in (0,1,2,127,128,255):
 for dead in (0,128):probes.append(('fire',128,128,128,128,0,0,cause,dead,False))
areas=[('arcade_game_state',54),('arcade_enemies',88),('arcade_life',4),('arcade_sound_ram',155)]
guard_areas=[('vram',1008),('palette',226),('frequency_cache',9),('arcade_progress',4),('arcade_fruit',5),('arcade_rocks',18),('arcade_inflate',8)]
def check(elf):
 rows=[]
 with launch(root/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
  s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20)
  for kind,px,py,ex,ey,state,slot,cause,dead,multiple in probes:
   s.run_to('ArcadeFrame');g=[0]*54;g[0:4]=[113,128,2,2];g[5]=16;g[7]=1;g[29:35]=[255]*6
   enemies=[188]+[0]*10;enemies*=8
   if kind=='fire':enemies[:11]=[1,64,0,65,96,0,0,5,0x24,2,0]
   s.write('arcade_game_state',g);s.write('arcade_enemies',enemies);s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,0]);s.write('arcade_progress',[128,0,104,16]);s.write('arcade_rocks',[96,255,0]*6)
   terrain=s.memory('vram',1008);terrain[56:]=[140]*952;s.write('vram',terrain)
   before=s.run_to('ArcadePlayerFireHit' if kind=='fire' else 'ArcadePlayerContact');s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
   original=s.read_many(areas);guards=s.read_many(guard_areas)
   g=[0]*54;g[:4]=[px,py,2,2];g[5]=dead;g[6]=3;g[7]=1;g[17]=0x5a
   e=([188]+[0]*10)*8;at=slot*11;e[at]=state;e[at+3:at+5]=[ex,ey]
   if multiple:e[:11]=[0,0,0,px,py,0,0,0,0,0,0]
   s.write('arcade_game_state',g);s.write('arcade_enemies',e);s.write('arcade_life',[0,37,2,cause]);s.write('arcade_sound_ram',[0]*155)
   if kind=='fire':s.command(f'WRITE_REG R24 {ex}');s.command(f'WRITE_REG R22 {ey}')
   start=s.command('READ_REGS');after=s.step_out();output=s.read_many(areas)
   assert after['regs'][1]==0 and not after['sreg']&128
   assert all(after['regs'][n]==start['regs'][n] for n in [*range(2,18),28,29]),'callee register clobbered'
   assert s.read_many(guard_areas)==guards,'unrelated SRAM changed'
   chosen=0 if multiple else slot
   hit=not cause&128 and ((abs(px-ex)<11 and abs(py-ey)<11) if kind=='fire' else (not state&188 and abs(px-ex)+abs(py-ey)<10))
   if hit:
    cause=(cause&254)|int(kind=='fire')
    if not dead:
     g[5]|=128;g[6]=0x4d;g[17]=0
     if kind=='contact':e[chosen*11]&=253;e[chosen*11+8]=0x24 if e[chosen*11]&1 else 0x20
   assert output['arcade_game_state']==g and output['arcade_enemies']==e
   assert output['arcade_life']==[0,160 if hit and not dead else 37,2,cause]
   rows.append(dict(kind=kind,player=[px,py],target=[ex,ey],state=state,slot=slot,cause=cause,dead=dead,multiple=multiple,hit=hit,cycles=(after['cycle']-start['cycle'])&0xffffffff,output_sha256=hashlib.sha256(json.dumps(output,sort_keys=True).encode()).hexdigest()))
   # Natural calls were arranged to miss. Restore their complete state and
   # requests before resuming the live caller with interrupts enabled.
   for name,data in original.items():s.write(name,data)
   s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
 return rows
old=check(build/'DIGDUG-arcade-128k-iter108.elf');new=check(elf)
for a,b in zip(old,new):
 assert {k:v for k,v in a.items() if k!='cycles'}=={k:v for k,v in b.items() if k!='cycles'},(a,b)
 b['baseline_cycles']=a['cycles'];b['cycles_saved']=a['cycles']-b['cycles']
result=dict(passed=True,elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),baseline_elf_sha256=hashlib.sha256((build/'DIGDUG-arcade-128k-iter108.elf').read_bytes()).hexdigest(),cases=len(new),rows=new,ABI_and_native_state_guards=True,scope='Both linked builds match independent geometry/state oracle and each other including sound requests. IRQs disabled only during helper probes; deliberately missing natural caller state restored before resuming.')
(build/'cuex-contact-fast.json').write_text(json.dumps(result,indent=2)+'\n')
for kind in ('contact','fire'):
 rows=[r for r in new if r['kind']==kind];print(kind,'cases',len(rows),'cycle savings',min(r['cycles_saved'] for r in rows),max(r['cycles_saved'] for r in rows))
print('Contact/flame linked C/ASM: PASS',len(new),'cases, exact state/requests, geometry, slot priority, ABI and SRAM guards')
