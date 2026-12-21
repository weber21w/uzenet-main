"""Linked presentation leaves versus the preceding AVR C and independent math.

Exhaust every coordinate input. Check smoothing boundaries and 16-bit wrap,
all walking state bytes, sprite edges/capacity, complete SRAM and AVR ABI.
The old inlined walk function is built separately from the saved C source;
its standalone cycle total is not the former render call-site cost.
Run in WSL (avr-gcc and binutils required).
"""
from pathlib import Path
import argparse,collections,hashlib,json,random,re,subprocess
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path,required=True);a=p.parse_args()
old_dir=a.baseline_dir.resolve();out=R/'build/asm-presentation-reference';out.mkdir(exist_ok=True)
code=(old_dir/'walk_motion.inc').read_text();start=code.index('static s16 SmoothWalkX');end=code.index('static s16 SmoothAxis')
reference='''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
s16 walkPosition[2];u8 walkGroup[2],walkValid;
'''+code[start:end].replace('static s16 SmoothWalkX','s16 SmoothWalkX')+'\nint main(void){return 0;}\n'
(out/'walk.c').write_text(reference)
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fno-toplevel-reorder','-fno-split-wide-types',
 '-fno-tree-ter','-ffunction-sections','-Wl,--gc-sections,-u,SmoothWalkX',str(out/'walk.c'),'-o',str(out/'Barbarian.elf')],check=True)
for cmd,suffix in ((['avr-nm','-n'],'.sym'),(['avr-objdump','-d','-z'],'.lss')):
 (out/('Barbarian'+suffix)).write_text(subprocess.check_output(cmd+[str(out/'Barbarian.elf')],text=True))
class Leaf(avr.AVR):
 def before_step(self):
  if self.label=='new':
   assert self.code[self.pc][1] not in ('push','pop','call','rcall','cli','sei','in','out'),('Not a stack-free leaf',self.pc)
  return False
def load(folder,label):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Leaf('three');cpu.sym=avr.symbols('three');cpu.label=label
 return cpu
old=load(old_dir,'old');new=load(R/'default','new');walk=load(out,'walk C reference')
for cpu in (old,new):cpu.flash[:61440]=(old_dir/'BARBARIA.uze' if cpu is old else R/'default/BARBARIN.UZE').read_bytes()[512:61952]
rng=random.Random(0x50524553454e54)
metrics=collections.defaultdict(lambda:dict(cases=0,before_cycles=0,after_cycles=0,slower_cases=0))
def s16(v):return ((v+32768)&65535)-32768
def put(cpu,n,v,count=1):q=cpu.sym[n];cpu.mem[q:q+count]=(v&((1<<(count*8))-1)).to_bytes(count,'little')
def prepare(cpu,regs):
 cpu.r[:]=regs;cpu.r[1]=0;cpu.mem[:]=bytes([165])*65536
 cpu.stack=[];cpu.calls=[];cpu.cycles=0
def finish(cpu,regs,name):
 cpu.run(cpu.sym[name],-1)
 assert cpu.r[1]==0 and cpu.r[2:18]==regs[2:18] and cpu.r[28:30]==regs[28:30],('ABI',cpu.label,name)
 assert not cpu.stack and not cpu.calls
def record(name,before,after):
 m=metrics[name];m['cases']+=1;m['before_cycles']+=before.cycles;m['after_cycles']+=after.cycles
 m['slower_cases']+=after.cycles>before.cycles
for value in range(65536):
 regs=[rng.randrange(256) for _ in range(32)];regs[1]=0
 numerator=s16((value-6)*16);expected=(abs(numerator)//3)*(-1 if numerator<0 else 1)
 for cpu in (old,new):
  prepare(cpu,regs);cpu.setword(24,value);finish(cpu,regs,'GridScreenX')
  assert s16(cpu.word(24))==expected,('Coordinate',cpu.label,value,numerator,expected,cpu.word(24))
  assert cpu.mem==bytes([165])*65536
 record('coordinate',old,new)
print('Coordinate: all 65536 inputs match',flush=True)
def approach(position,target,ticks,rate,valid,threshold,death=False):
 target=s16(target*16);difference=s16(target-position);step=s16(ticks*rate)
 if not valid or death or ((difference+threshold)&65535)>threshold*2:return target
 if difference>step:difference=step
 if difference<s16(-step):difference=s16(-step)
 return s16(position+difference)
axis_cases=0
for case in range(7000):
 target=rng.randrange(-32768,32768);delta=(-513,-512,-511,-257,-256,-255,-1,0,1,255,256,257,511,512,513)[case%15]
 position=s16(target*16-delta) if case%3 else rng.randrange(-32768,32768)
 valid=(0,1,255)[case%3];ticks=(0,1,2,6,7,255,256,32768,65535)[case//3%9]
 rate=(0,1,7,9,32,64,255)[case//27%7];want=approach(position,target,ticks,rate,valid,512)
 regs=[rng.randrange(256) for _ in range(32)];regs[1]=0;ptr=0x3100+(case%257)
 for cpu in (old,new):
  prepare(cpu,regs);put(cpu,'walkValid',valid)
  cpu.mem[ptr:ptr+2]=(position&65535).to_bytes(2,'little');expected=bytearray(cpu.mem);expected[ptr:ptr+2]=(want&65535).to_bytes(2,'little')
  cpu.setword(24,ptr);cpu.setword(22,target);cpu.setword(20,ticks);cpu.r[18]=rate
  finish(cpu,regs,'SmoothAxis')
  assert s16(cpu.word(24))==want>>4 and cpu.mem==expected,('Axis',cpu.label,case,position,target,ticks,rate,valid,want,cpu.word(24))
 record('axis',old,new);axis_cases+=1
print('Axis:',axis_cases,'cases match',flush=True)
walk_cases=0
for case in range(8192):
 state=s16(case%256);state=state if state<128 else state-256
 player=(case//256)&1;valid=(0,1)[case//512&1];ticks=(0,1,6,65535)[case//1024%4]
 target=rng.randrange(-32768,32768);delta=(-257,-256,-255,-1,0,1,255,256,257)[case//17%9]
 position=s16(target*16-delta);group=((state-4)&255)//5;want=approach(position,target,ticks,9 if group<4 else 32,valid,256,state>=78)
 groups=[rng.randrange(256),rng.randrange(256)];positions=[rng.randrange(65536),rng.randrange(65536)];positions[player]=position&65535
 want_groups=groups[:]
 if not valid or group<4:want_groups[player]=group
 regs=[rng.randrange(256) for _ in range(32)];regs[1]=0
 for cpu in (walk,new):
  prepare(cpu,regs);put(cpu,'walkValid',valid)
  for i in range(2):
   q=cpu.sym['walkPosition']+i*2;cpu.mem[q:q+2]=positions[i].to_bytes(2,'little');cpu.mem[cpu.sym['walkGroup']+i]=groups[i]
  expected=bytearray(cpu.mem);q=cpu.sym['walkPosition']+player*2;expected[q:q+2]=(want&65535).to_bytes(2,'little');expected[cpu.sym['walkGroup']:cpu.sym['walkGroup']+2]=bytes(want_groups)
  cpu.r[24]=player;cpu.setword(22,target);cpu.r[20]=state&255;cpu.setword(18,ticks)
  finish(cpu,regs,'SmoothWalkX')
  assert s16(cpu.word(24))==want>>4 and cpu.mem==expected,('Walk',cpu.label,case,state,player,target,position,ticks,want,cpu.word(24))
 record('walk_standalone',walk,new);walk_cases+=1
print('Walk:',walk_cases,'cases match',flush=True)
def table(file,name):
 text=re.sub(r'/\*.*?\*/','',file.read_text(),flags=re.S)
 body=re.search(r'\b'+name+r'\[[^;]*?=\s*\{(.*?)\};',text,re.S)[1]
 return list(map(int,re.findall(r'\d+',body)))
widths=table(R/'data/sprite-ids.inc','sprite_widths');heights=table(R/'data/sprite-ids.inc','sprite_heights')
sprite_cases=0
for case in range(14000):
 f=(case//3)%256;flags=rng.randrange(256);count=case%7
 x=(-32768,-32743,-100,-80,-75,-74,-73,-65,-40,-39,-38,-27,-26,-25,0,173,174,175,199,200,201,214,225,226,32741,32742,32767)[case//7%27]
 y=(-32768,-80,-79,-1,0,1,47,80,127,128,129,32767)[case//189%12]
 if case%4==0:x=rng.randrange(-32768,32768);y=rng.randrange(-32768,32768)
 xx=s16(x+26);accepted=count<4 and f<len(widths)
 if accepted:accepted=s16(xx+widths[f])>-12 and xx<226 and s16(y+heights[f])>0 and (y&65535)<128
 regs=[rng.randrange(256) for _ in range(32)];regs[1]=0
 for cpu in (old,new):
  prepare(cpu,regs);put(cpu,'nextSprite',count);expected=bytearray(cpu.mem)
  if accepted:
   expected[cpu.sym['nextSprite']]=count+1;q=cpu.sym['spr']+count*6
   expected[q:q+6]=(xx&65535).to_bytes(2,'little')+(y&65535).to_bytes(2,'little')+bytes((f,flags))
  cpu.setword(24,x);cpu.setword(22,y);cpu.r[20]=f;cpu.r[18]=flags
  finish(cpu,regs,'BlitSprite')
  assert cpu.mem==expected,('Sprite',cpu.label,case,x,y,f,count,accepted)
 record('sprite',old,new);sprite_cases+=1
assert all(metrics[k]['after_cycles']<metrics[k]['before_cycles'] for k in metrics)
report=dict(passed=True,metrics=dict(metrics),coordinate_inputs=65536,axis_cases=axis_cases,
 walk_cases=walk_cases,sprite_cases=sprite_cases,exact_memory=True,exact_results=True,abi_preserved=True,
 all_walking_state_bytes=True,signed_wrap_and_truncation=True,assembly_saved_stack_bytes=0,
 assembly_leaf_instructions_audited=True,
 cycle_note='Bus/IRQ excluded. Walk baseline is separately compiled original C, not the old inline render call site. Final RET excluded equally by the model.',
 rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
 baseline_sha256=hashlib.sha256((old_dir/'BARBARIA.uze').read_bytes()).hexdigest(),
 walk_reference_sha256=hashlib.sha256(reference.encode()).hexdigest())
(R/'build/asm-presentation-check.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
