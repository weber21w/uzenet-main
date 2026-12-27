#!/usr/bin/env python3
"""Compare linked assembly voice updates to the prior C build and an integer oracle."""
from pathlib import Path
import hashlib,json
from cuzebox_session import launch
ROOT=Path(__file__).resolve().parents[2];BASE=ROOT/'arcade/game-128k';ELF=BASE/'DIGDUG-arcade-128k.elf'
# All queue slots/channels, source/destination alias, cache-byte misses,
# 20-bit masking, metadata truncation, invalid channels and pitch boundaries.
probes=[]
for slot in range(6):
 for channel in range(3):
  for mode in ('hit','low','mid','high'):
   probes.append((channel,0xdea54321,255-slot,255-channel,slot,(slot+1)%6,mode))
for frequency in (0,1,0xffff,0x10000,0xfffff,0xffffffff):
 for channel in range(3):probes.append((channel,frequency,8,16,channel,channel,'hit' if frequency&1 else 'low'))
for channel in (3,255):probes.append((channel,0xffffffff,255,255,5,0,'hit'))
def oracle(controls,cache,build,queue,args):
 channel,f,w,v=args
 if channel>=3:return
 f&=0xfffff;packed=len(controls)==78;stride=13 if packed else 16;voice=4 if packed else 5
 at=build+channel*voice;ci=channel*3
 if packed:
  controls[at+2]=(controls[at+2]&31)|((w&7)<<5);controls[at+3]=v&15
 else:controls[at+3]=(w&7)<<5;controls[at+4]=v&15
 if int.from_bytes(bytes(cache[ci:ci+3]),'little')==f:
  previous=(queue if packed else queue*16)+channel*voice
  for n in range(2 if packed else 3):controls[at+n]=controls[previous+n]
  if packed:controls[at+2]=(controls[at+2]&224)|(controls[previous+2]&31)
 else:
  cache[ci:ci+3]=list(f.to_bytes(3,'little'))
  step=(f*349440000+28636360//2)//28636360
  if packed:
   controls[at:at+2]=list((step&65535).to_bytes(2,'little'))
   controls[at+2]=(controls[at+2]&224)|((step>>16)&31)
  else:controls[at:at+3]=list(step.to_bytes(3,'little'))
def check(elf):
 rows=[]
 with launch(ROOT/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
  packet=(s.symbols['namco_queue_read']-s.symbols['namco_controls'])//6;size=packet*6
  s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20)
  for ch,f,w,v,source,dest,mode in probes:
   before=s.run_to('NamcoSetVoice');s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
   original=s.read_many([('namco_controls',size),('frequency_cache',9),('namco_build_offset',1),('namco_queue_write',1)])
   guards=s.read_many([('arcade_game_state',54),('arcade_enemies',88),('arcade_life',4),('arcade_progress',4),('arcade_fruit',5),('arcade_hud_pointers',64),('palette',226)])
   controls=[(n*37+19)&255 for n in range(size)];cache=[31]*9
   if ch<3:
    cache[ch*3:ch*3+3]=list((f&0xfffff).to_bytes(3,'little'))
    if mode!='hit':cache[ch*3+('low','mid','high').index(mode)]^=1
   expected=controls.copy();expected_cache=cache.copy();oracle(expected,expected_cache,dest*packet,(source*packet if packet==13 else source),(ch,f,w,v))
   s.write('namco_controls',controls);s.write('frequency_cache',cache);s.write('namco_build_offset',[dest*packet]);s.write('namco_queue_write',[source*packet if packet==13 else source])
   for reg,value in {24:ch,20:f&255,21:(f>>8)&255,22:(f>>16)&255,23:f>>24,18:w,16:v}.items():s.command(f'WRITE_REG R{reg} {value}')
   start=s.command('READ_REGS');after=s.step_out()
   assert after['regs'][1]==0 and not after['sreg']&128
   assert all(after['regs'][r]==start['regs'][r] for r in [*range(2,18),28,29]),('ABI',ch,mode)
   assert s.memory('namco_controls',size)==expected,(ch,f,mode,'controls')
   assert s.memory('frequency_cache',9)==expected_cache,(ch,f,mode,'cache')
   assert s.memory('namco_build_offset')==[dest*packet] and s.memory('namco_queue_write')==[source*packet if packet==13 else source]
   assert s.read_many([(name,len(data)) for name,data in guards.items()])==guards
   rows.append(dict(channel=ch,frequency=f,mode=mode,source=source,destination=dest,cycles=(after['cycle']-start['cycle'])&0xffffffff))
   # Apply the natural call's result before returning to its live producer.
   r=before['regs'];natural_f=sum(r[20+n]<<(8*n) for n in range(4))
   oracle(original['namco_controls'],original['frequency_cache'],original['namco_build_offset'][0],original['namco_queue_write'][0],(r[24],natural_f,r[18],r[16]))
   for name,data in original.items():s.write(name,data)
   s.command(f'WRITE_REG R16 {r[16]}');s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
 return rows
old=check(BASE/'DIGDUG-arcade-128k-iter106.elf');new=check(ELF)
for a,b in zip(old,new):
 assert {k:v for k,v in a.items() if k!='cycles'}=={k:v for k,v in b.items() if k!='cycles'}
 b['baseline_cycles']=a['cycles'];b['cycles_saved']=a['cycles']-b['cycles']
result=dict(passed=True,elf_sha256=hashlib.sha256(ELF.read_bytes()).hexdigest(),baseline_elf_sha256=hashlib.sha256((BASE/'DIGDUG-arcade-128k-iter106.elf').read_bytes()).hexdigest(),cases=len(new),ABI_and_state_guards=True,rows=new,scope='IRQs disabled during isolated calls; both linked versions match independent integer oracle; natural caller result restored before resuming. Runtime queue checks are separate.')
(BASE/'cuex-voice-fast.json').write_text(json.dumps(result,indent=2)+'\n')
for mode in ('hit','low','mid','high'):
 rows=[r for r in new if r['mode']==mode and r['channel']<3]
 print(mode,sorted(set((r['baseline_cycles'],r['cycles'],r['cycles_saved']) for r in rows)))
print('Linked voice updates: PASS',len(new),'cases; C/ASM/oracle equivalence, ABI and state guards')
