"""Check linked AVR span ordering and exact paint calls against C/Python."""
from pathlib import Path
import argparse,hashlib,json,random,re,subprocess
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path)
p.add_argument('--baseline-gap',type=int,default=6);args=p.parse_args()
out=R/'build/asm-span-reference';out.mkdir(exist_ok=True)
# Compile the retained host algorithm independently, using its original ABI.
reference='''#include <stdint.h>
typedef uint8_t u8;typedef struct{u8 left,right;const u8 *data;u8 sourceLeft;} ComposeRow;
extern void ComposeSpan(u8,u8,u8,ComposeRow*);
void CComposeSpans(u8 y,u8 spans,u8 *left,u8 *right,ComposeRow *rows){
'''
source=(R/'platform/compositor.inc').read_text()
gap=int(re.search(r'if\(left\[i\]<=\(u8\)\(hi\+(\d+)\)',source)[1]);assert 0<=gap<=148
start=source.index('        for(u8 i=0;i<spans;i++)for(u8 j=')
reference+=source[start:source.index('\n#endif',start)]+ '\n}\n'

c=out/'reference.c';c.write_text(reference,encoding='utf-8',newline='\n')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-nostartfiles','-Wl,-e,CComposeSpans',
    '-Wl,--defsym,ComposeSpan=0x7000',str(c),'-o',str(out/'reference.elf')],check=True)
for command,suffix in ((['avr-nm','-n'],'.sym'),(['avr-objdump','-d','-z'],'.lss')):
    (out/('reference'+suffix)).write_text(subprocess.check_output(command+[str(out/'reference.elf')],text=True))
class Merge(avr.AVR):
 def io_read(self,p):
  assert p in (61,62,63)
  return self.sp&255 if p==61 else self.sp>>8 if p==62 else 128
 def io_write(self,p,v):
  assert p in (61,62,63)
  if p==61:self.sp=(self.sp&65280)|v
  elif p==62:self.sp=(self.sp&255)|(v<<8)
 def push_byte(self,v):self.mem[self.sp]=v;self.sp-=1;self.low_sp=min(self.low_sp,self.sp)
 def pop_byte(self):self.sp+=1;return self.mem[self.sp]
 def before_step(self):
  if self.pc!=self.emit:
   assert self.code[self.pc][1] not in ('cli','sei'),'Interrupt state changed'
   return False
  self.spans.append((self.r[24],self.r[22],self.r[20],self.word(18)))
  for reg in list(range(18,28))+[30,31]:self.r[reg]=(reg*23+len(self.spans)*7)&255
  self.r[0]=173;self.r[1]=0;self.c=1;self.z=0;self.t=1;self.s=0
  if not self.calls:return True
  self.pc=self.calls.pop();self.cycles+=4;return False
def load(folder,stem):
 avr.artifact=lambda profile,suffix:folder/(stem+suffix)
 cpu=Merge('three');sym=avr.symbols('three');cpu.emit=sym['ComposeSpan'];return cpu,sym
new,ns=load(O,'Barbarian');old,cs=load(out,'reference');rng=random.Random(0x5350414e)
baseline,bs=load(args.baseline_dir.resolve(),'Barbarian') if args.baseline_dir else (None,None)
baseline_cycles=0
totals={k:dict(paint_calls=0,payload_bytes=0) for k in ('current','baseline')}
before=after=maximum_stack=0;groups={str(n):dict(cases=0,before_cycles=0,after_cycles=0) for n in range(1,6)}
for case in range(12000):
 n=case%6;y=case%128;left=[];right=[]
 for i in range(n):
  lo=rng.randrange(108);hi=rng.randrange(lo,108)
  if case%13==0:lo,hi=107,0
  if i and case%7==0:lo=min(107,right[-1]+(case//7)%9);hi=min(107,lo+rng.randrange(20))
  left.append(lo);right.append(hi)
 want_left=left[:];want_right=right[:]
 for i in range(n):
  for j in range(i+1,n):
   if want_left[j]<want_left[i]:
    want_left[i],want_left[j]=want_left[j],want_left[i]
    want_right[i],want_right[j]=want_right[j],want_right[i]
 def expected(threshold):
  spans=[]
  if n:
   lo,hi=want_left[0],want_right[0]
   for l,r in zip(want_left[1:],want_right[1:]):
    if l>=r:continue
    if l<=hi+threshold:hi=max(hi,r)
    else:
     if lo<hi:spans.append((y,lo,hi,0x3300))
     lo,hi=l,r
   if lo<hi:spans.append((y,lo,hi,0x3300))
  return spans
 registers=[rng.randrange(256) for _ in range(32)];registers[1]=0
 variants=[(new,ns,'BarbComposeSpans'),(old,cs,'CComposeSpans')]
 if baseline:variants.append((baseline,bs,'BarbComposeSpans'))
 for cpu,sym,name in variants:
  # The C reference requires at least one span, as at its original call site.
  if not n and cpu is old:continue
  cpu.mem[:]=bytes([165])*65536;cpu.r[:]=registers;cpu.calls=[];cpu.stack=[];cpu.cycles=0;cpu.spans=[]
  cpu.sp=cpu.low_sp=4351;cpu.r[24]=y;cpu.r[22]=n
  for reg,value in ((20,0x30fe),(18,0x31fe),(16,0x3300)):cpu.setword(reg,value)
  cpu.mem[0x30fe:0x30fe+n]=bytes(left);cpu.mem[0x31fe:0x31fe+n]=bytes(right);saved=cpu.r[:]
  cpu.run(sym[name],-1)
  spans=expected(args.baseline_gap if cpu is baseline else gap)
  assert cpu.spans==spans,(name,case,left,right,cpu.spans,spans)
  if cpu is not old:
   total=totals['baseline' if cpu is baseline else 'current']
   total['paint_calls']+=len(spans);total['payload_bytes']+=sum(hi-lo for _,lo,hi,_ in spans)
  assert cpu.mem[0x30fe:0x30fe+n]==bytes(want_left) and cpu.mem[0x31fe:0x31fe+n]==bytes(want_right)
  assert all(cpu.mem[p]==165 for p in (0x30fd,0x30fe+n,0x31fd,0x31fe+n))
  assert cpu.r[1]==0 and cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30],(name,case,'ABI')
  assert cpu.sp==4351 and not cpu.calls and not cpu.stack
  if n and cpu is baseline:baseline_cycles+=cpu.cycles
  if n and cpu is not baseline:
   field='after_cycles' if cpu is new else 'before_cycles';groups[str(n)][field]+=cpu.cycles
  if cpu is new:maximum_stack=max(maximum_stack,4351-cpu.low_sp)
 if n:groups[str(n)]['cases']+=1;before+=old.cycles;after+=new.cycles
assert after<before,(before,after)
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest(),cases=12000,
    maximum_spans=5,exact_ordered_paint_calls=True,exact_sorted_arrays=True,merge_gap_bytes=gap,
    empty_spans=True,abi_preserved=True,interrupts_unchanged=True,before_cycles=before,after_cycles=after,
    maximum_saved_register_bytes=maximum_stack,groups=groups,paint_totals=totals,
    reference_note='Standalone AVR C compiled from retained host algorithm; actual frame timings measured separately.')
if baseline:
 report.update(baseline_sha256=hashlib.sha256((args.baseline_dir/'BARBARIA.uze').read_bytes()).hexdigest(),
    baseline_merge_gap_bytes=args.baseline_gap,previous_assembly_cycles=baseline_cycles,
    previous_assembly_improvement_percent=100*(1-after/baseline_cycles))
(R/'build/span-merge-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
