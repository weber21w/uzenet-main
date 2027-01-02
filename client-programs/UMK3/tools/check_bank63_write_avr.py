"""Linked bank63 writer: post-service raster gate and exact SPI arguments.

Synthetic beam changes exercise the actual AudioBusWait machine code. This
does not measure SPI duration or model interrupt nesting; the full emulator
pixel/audio/stack checks remain required.
"""
import argparse,hashlib,json,sys
from pathlib import Path
from avr_c_stack import CStack
from native_picture import asset_dir
from check_artifact_binding import identify_program
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,default=asset_dir());a=p.parse_args();out=a.candidate.resolve()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
avr.artifact=lambda profile,suffix:out/('MK'+suffix)
class CPU(CStack,avr.AVR):
 def io_read(self,p):return self.mem[32+p]
 def io_write(self,p,v):self.mem[32+p]=v
 def before_step(self):
  if self.guard_start<=self.pc<self.guard_end and self.cycles>=self.next_tick:
   self.mem[self.sym['sync_pulse']]=(self.mem[self.sym['sync_pulse']]+1)%254
   self.next_tick=self.cycles+32
  return super().before_step()
c=CPU('write');c.sym={q[-1].split('.lto_priv.')[0]:int(q[0],16)&65535 for l in (out/'MK.sym').read_text().splitlines() if len(q:=l.split()) in (3,4)}
size=next(int(q[1],16) for l in (out/'MK.sym').read_text().splitlines() if len(q:=l.split())==4 and q[-1]=='AudioBusWait')
c.guard_start=c.sym['AudioBusWait'];c.guard_end=c.guard_start+size
binding=identify_program(out);rom=(out/'MK.bin').read_bytes();c.flash[:len(rom)]=rom
c.breakpoints={c.sym['AudioService'],c.sym['SpiRamWriteFrom']};cases=delayed=0
for n in (64,):
 for address in (0,0x8000,0xb000):
  for phase in (0,1):
   for pulse in range(254):
    for service_change in (False,True):
     c.mem[256:4352]=bytes(4096);c.r[:]=[0]*32;c.r[1]=0;c.setword(24,address);c.r[22]=n
     c.calls=[];c.stack=[];c.c=c.z=c.t=c.s=c.n=0;c.mem[0x5d:0x5f]=bytes([255,16]);c.next_tick=c.cycles+32
     for name,value in [('walk_ready',1),('render_lines_count',128),('first_render_line',68),('sync_phase',phase),('sync_pulse',pulse)]:c.mem[c.sym[name]]=value
     c.run(c.sym['PauseWrite'],-1);assert c.pc==c.sym['AudioService'],'Writer did not service audio before its guard'
     if service_change:c.mem[c.sym['sync_phase']]=1;c.mem[c.sym['sync_pulse']]=57
     before=c.mem[c.sym['sync_pulse']];started=c.cycles;c.next_tick=c.cycles+32
     c.pop();c.pop();resume=c.calls.pop();c.run(resume,-1)
     assert c.pc==c.sym['SpiRamWriteFrom'],'Writer did not reach the SPI primitive'
     got=(c.r[24],c.word(22),c.word(20),c.word(18));assert got==(63,address,c.sym['mk_row_scratch'],n),(n,address,phase,pulse,service_change,got)
     shown_phase=c.mem[c.sym['sync_phase']];shown_pulse=c.mem[c.sym['sync_pulse']]
     assert not shown_phase or not (57<=shown_pulse<185),('Guard admitted active scanout',n,phase,pulse,service_change,shown_pulse)
     if (service_change or phase) and 56<=before<=186+(n>>6):
      assert c.cycles-started>=32,'Guard did not wait for the changed beam';delayed+=1
     cases+=1
r=dict(passed=True,**binding,cases=cases,delayed_writes=delayed,checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),scope='3048 actual linked fixed64-byte bank63 writer cases: pause/cache destinations, both phase states and all254 pulse values, including audio service moving the beam into active scanout. SPI arguments and actual AudioBusWait gating are checked. Synthetic beam ticks do not establish physical transfer timing or IRQ nesting.')
(out/'bank63-write-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
