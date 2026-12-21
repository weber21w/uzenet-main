"""Compare linked fixed-geometry SPI guards with the original dynamic guard."""
from pathlib import Path
import hashlib,json,random,re
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
class Guard(avr.AVR):
 def before_step(self):
  size,op,args,_=self.code[self.pc]
  assert op not in ('in','out','cli','sei','push','pop'),'Guard touched IO/interrupt/stack'
  if op=='lds':
   address=int(args.split(',')[1],0)
   if address==self.sym['sync_phase']:
    self.poll+=1;self.observed.append(('phase',self.phase if self.poll<3 else 0))
    self.mem[address]=self.phase if self.poll<3 else 0
   if address==self.sym['sync_pulse']:
    self.observed.append(('pulse',self.pulse));self.mem[address]=self.pulse
  return False
def load(folder):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Guard('three');cpu.sym={p[-1]:int(p[0],16)&65535 for line in (folder/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
 return cpu
old=load(R/'build/kernel-before');new=load(R/'default');rng=random.Random(0x47554152)
cycles_before=cycles_after=cases=0
def check(entry,n,pulse,ready,phase):
 global cases,cycles_before,cycles_after
 regs=[rng.randrange(256) for _ in range(32)];regs[1]=0
 for cpu in (old,new):
  cpu.r[:]=regs;cpu.mem[:]=bytes(65536)
  cpu.mem[cpu.sym['first_render_line']]=68;cpu.mem[cpu.sym['render_lines_count']]=128
  cpu.mem[cpu.sym['walk_ready']]=ready
  if entry=='BarbGraphicsWait':cpu.r[18]=n
  else:cpu.setword(24,n)
  saved=cpu.r[:];cpu.poll=-1;cpu.phase=phase;cpu.pulse=pulse;cpu.observed=[]
  cpu.cycles=0;cpu.calls=[];cpu.stack=[];cpu.run(cpu.sym[entry],-1)
  assert cpu.r[1:18]==saved[1:18] and cpu.r[18]==saved[18] and cpu.r[20:25]==saved[20:25]
  assert cpu.r[28:32]==saved[28:32] and not cpu.calls and not cpu.stack,'ABI'
 assert old.observed==new.observed,(entry,n,pulse,ready,phase)
 if ready and phase:
  margin=(n>>6)&255;blocked=56<=pulse<=((186+margin)&255)
  assert new.poll==(3 if blocked else 0),(entry,n,pulse,new.poll,blocked)
 else:assert new.poll==(-1 if not ready else 0)
 assert new.cycles<=old.cycles
 cases+=1;cycles_before+=old.cycles+4;cycles_after+=new.cycles+4
for n in range(256):
 for pulse in range(256):check('BarbGraphicsWait',n,pulse,1,1)
for n in (0,1,32,63,64,96,107,127,128,191,255):
 for pulse in (0,55,56,57,185,186,187,190,191,252,255):
  for ready,phase in ((0,0),(0,1),(1,0)):check('BarbGraphicsWait',n,pulse,ready,phase)
for n in (0,1,31,32,63,64,95,96,107,128,255,256,257,511,512,1023,1024,2047,2048,4095,4096,16383,16384,65535):
 for pulse in range(256):check('AudioBusWait',n,pulse,1,1)
 for ready,phase in ((0,0),(0,1),(1,0)):check('AudioBusWait',n,128,ready,phase)
main=(R/'platform/main.c').read_text()
assert re.findall(r'SetRenderingParameters\(([^;]+)\);',main)==['FIRST_RENDER_LINE,FRAME_LINES']
core=(R/'platform/kernel/uzeboxCore.c').read_text()
assert 'render_lines_count=FRAME_LINES;' in core and 'first_render_line=FIRST_RENDER_LINE;' in core
defs=(R/'platform/sfa2/videoMode.def.h').read_text()
assert '#define FIRST_RENDER_LINE 68' in defs and '#define FRAME_LINES 128' in defs
report=dict(passed=True,cases=cases,rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
 baseline_sha256=hashlib.sha256((R/'build/kernel-before/BARBARIA.uze').read_bytes()).hexdigest(),
 first_render_line=68,render_lines=128,all_u8_lengths=True,all_pulse_values=True,
 audio_bus_16bit_lengths=True,exact_wait_decisions=True,abi_preserved=True,
 no_io_interrupt_or_stack_changes=True,geometry_initialization_checked=True,
 before_cycles=cycles_before,after_cycles=cycles_after)
(R/'build/graphics-guard-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
