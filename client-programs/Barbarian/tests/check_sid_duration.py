"""Compare linked extended-duration commands with the preceding player."""
from pathlib import Path
import argparse,hashlib,json
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument("--already-cached",action="store_true");p.add_argument('--baseline-dir',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--rom-dir',type=Path,default=R/'default/editions/original');args=p.parse_args()
class Player(avr.AVR):
 def io_read(self,p):
  if p==61:return self.sp&255
  if p==62:return self.sp>>8
  if p==63:return self.c|self.z<<1|self.n<<2|self.s<<4|self.t<<6|self.irq<<7
  raise AssertionError(('IO',p))
 def io_write(self,p,v):
  if p==61:self.sp=(self.sp&65280)|v
  elif p==62:self.sp=(self.sp&255)|(v<<8)
  elif p==63:self.c=v&1;self.z=(v>>1)&1;self.n=(v>>2)&1;self.s=(v>>4)&1;self.t=(v>>6)&1;self.irq=v>>7
  else:raise AssertionError(('IO',p))
 def push_byte(self,v):self.mem[self.sp]=v;self.sp-=1
 def pop_byte(self):self.sp+=1;return self.mem[self.sp]
 def before_step(self):
  if self.code[self.pc][1] in ('cli','sei'):
   self.irq=int(self.code[self.pc][1]=='sei');self.mask_ops+=1
  if self.pc not in self.readers:return False
  n=self.readers[self.pc];at=self.word(24);value=0
  if n==0:
   n=self.r[20];dest=self.word(22);self.mem[dest:dest+n]=self.source[at:at+n]
  else:value=self.source[at]|(self.source[at+1]<<8 if n==2 else 0)
  self.trace.append((at,n))
  for reg in [0]+list(range(18,28))+[30,31]:self.r[reg]=(reg*29+len(self.trace)*13)&255
  self.r[1]=0;self.setword(24,value);self.pc=self.calls.pop();self.cycles+=4
  return False
def load(folder):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Player('three');cpu.sym=avr.symbols('three');cpu.readers={cpu.sym['ScoreRead']:1,cpu.sym['ScoreReadWord']:2,cpu.sym['ScoreReadBlock']:0}
 cpu.flash[:61440]=avr.rom_path(folder).read_bytes()[512:61952]
 return cpu
old=load(args.baseline_dir.resolve());new=load(args.rom_dir.resolve());minimum=100000;maximum=0;count=0;control_deltas={};command_deltas={}
trials=[(v,p,a,b,0xf4) for v in range(3) for p in [0xc000,0xc0fe] for a in range(16) for b in range(16)]
trials += [(v,p,0,0,c) for v in range(3) for p in [0xc000,0xc0fe] for c in list(range(0xd0))+[0xf0,0xf3,0xf5,0xf6,0xf7,0xf8,0xf9]]
for voice,pattern,a,b,command in trials:
 outputs=[]
 for cpu in [old,new]:
  cpu.mem[:]=bytes(65536);cpu.r[:]=[73]*32;cpu.r[1]=0;cpu.calls=[];cpu.stack=[];cpu.cycles=0;cpu.trace=[];cpu.source=bytearray(65536);cpu.sp=0x3f00;cpu.irq=1;cpu.mask_ops=0
  cpu.source[0xa029:0xa02b]=pattern.to_bytes(2,'little');cpu.source[pattern:pattern+4]=bytes([command,a|0xa0,b|0x50,0xf0])
  for i in range(16):cpu.source[0x9ef3+i*2:0x9ef5+i*2]=(257*i+3).to_bytes(2,'little')
  start=cpu.sym['score'];cpu.mem[start+25+32+81+voice]=128
  if command==0xf8:
   cpu.mem[start+25+32+84+voice]=128;cpu.mem[start+25+32+36+voice*2]=3
  saved=cpu.r[:];cpu.run(cpu.sym['sequence'],-1)
  assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0 and not cpu.stack and not cpu.calls and cpu.sp==0x3f00 and cpu.irq==1
  outputs.append((bytes(cpu.mem[start:start+157]),cpu.word(24),cpu.mem[cpu.sym['score_sequenced']]))
 assert outputs[0]==outputs[1] and old.mask_ops==new.mask_ops,(voice,pattern,a,b)
 if command!=0xf4:
  assert old.trace==new.trace,(command,old.cycles,new.cycles)
  if command<0xd0 or command==0xf0:assert new.cycles<=old.cycles,(command,old.cycles,new.cycles)
  command_deltas[hex(command)]=new.cycles-old.cycles
  delta=new.cycles-old.cycles;control_deltas[str(delta)]=control_deltas.get(str(delta),0)+1
  count+=1;continue
 filtered=[];seen=0
 for item in old.trace:
  if item==(pattern+2,1):
   seen+=1
   if seen>1:continue
  filtered.append(item)
 assert seen==(1 if args.already_cached else 3) and new.trace==filtered and new.trace.count((pattern+2,1))==1
 saved_cycles=old.cycles-new.cycles;assert saved_cycles>=0 if args.already_cached else saved_cycles>0
 minimum=min(minimum,saved_cycles);maximum=max(maximum,saved_cycles);count+=1
report=dict(passed=True,cases=count,reads_before=(1 if args.already_cached else 3),reads_after=1,control_cycle_deltas=control_deltas,command_cycle_deltas=command_deltas,minimum_parser_cycles_saved=minimum,maximum_parser_cycles_saved=maximum,read_bodies_excluded=True,score_state_and_driver_timing_exact=True,abi_preserved=True,interrupts_preserved=True,baseline_sha256=hashlib.sha256(avr.rom_path(args.baseline_dir).read_bytes()).hexdigest(),rom_sha256=hashlib.sha256(avr.rom_path(args.rom_dir).read_bytes()).hexdigest())
args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2)+'\n');print(report)
