"""Linked frame orchestration versus preceding AVR C and an independent oracle.

Helpers are ABI-clobbering stubs with deterministic row/cursor state. Compare
all helper arguments and call order, HUD skips, audio spacing, frame metadata,
history copies and retained/early returns. Native tests cover actual helpers.
"""
from pathlib import Path
import argparse,collections,hashlib,json,random,re
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path,required=True);a=p.parse_args()
def table(name):
 body=re.search(r'\b'+name+r'\[[^;]*?=\s*\{(.*?)\};',(R/'data/sprite-spanfmt.inc').read_text(),re.S)[1]
 return list(map(int,re.findall(r'\d+',body)))
sizes=[v&511 for v in table('barbSpriteBytes')]
small_limit=int(re.search(r'#define BARB_SMALL_SPRITE_CACHE_BYTES (\d+)',(R/'data/sprite-spanfmt.inc').read_text())[1])
SIZES=dict(back=2,nextSprite=1,endingWanted=1,composeEnding=2,smallSwap=1,cachedPose=4,
 composeCount=2,bloodVersion=1,bloodDrawn=2,bloodVictim=1,bloodDrawnFrame=2,
 composeCamera=2,camera=1,composeHistory=48,spr=24,bloodBounds=8,bloodCommand=12,barbRetained=2)
def row_values(case,y,count):
 left=bytes((case*3+y*7+i*23)%108 for i in range(count))
 right=bytes((case*11+y*3+i*31)%108 for i in range(count))
 rows=bytes((case+y+i*13)&255 for i in range(count*5))
 return left,right,rows
def blood_row(case,y):return bytes(((case+y*3)%108,(case*17+y*5)%108))
def oracle(state,case,retained,changed,first,last):
 s={k:bytearray(v) for k,v in state.items()};calls=[]
 s['nextSprite'][0]=min(s['nextSprite'][0],4);current=s['nextSprite'][0]
 buffer=int(any(s['back']));scroll=s['endingWanted'][0]!=s['composeEnding'][buffer]
 calls.append(('retain',))
 if retained:
  n=(int.from_bytes(s['barbRetained'],'little')+1)&65535;s['barbRetained'][:]=n.to_bytes(2,'little')
  return s,calls,0
 swap=int(current>3 and sizes[s['spr'][22]]>small_limit)
 if swap!=s['smallSwap'][0]:s['smallSwap'][0]=swap;s['cachedPose'][2:4]=b'\xff\xff'
 count=max(current,s['composeCount'][buffer]);blood=s['bloodDrawn'][buffer]!=s['bloodVersion'][0]
 dirty=bytes((case+i*7)&3 for i in range(count));calls.append(('actors',buffer,count,dirty))
 s['composeCamera'][buffer]=s['camera'][0]
 if not changed and not blood and not scroll:return s,calls,1
 calls.append(('blade',));full=blood and (s['bloodVictim'][0] or s['bloodDrawnFrame'][buffer]!=255)
 if scroll:lo,hi=0,128
 else:
  calls.append(('range',buffer));lo,hi=first,last
  if full:lo=min(lo,24);hi=max(hi,118)
 for y in range(lo,hi):
  left,right,rows=row_values(case,y,count);calls.append(('prepare',y,buffer,count,dirty))
  if not s['endingWanted'][0] and y<3:continue
  if not y&3:calls.append(('audio',))
  if scroll or full and 24<=y<118:calls.append(('span',y,0,107,rows));continue
  spans=count
  if blood and not full:
   b=blood_row(case,y);calls.append(('blood',y,buffer));left+=b[:1];right+=b[1:];spans+=1
  if spans:calls.append(('spans',y,left,right,rows))
 if changed&2:calls.append(('remember',buffer))
 s['composeHistory'][buffer*24:buffer*24+current*6]=s['spr'][:current*6]
 s['composeCount'][buffer]=current;s['bloodBounds'][buffer*4:buffer*4+4]=s['bloodCommand'][:4]
 return s,calls,1

class Frame(avr.AVR):
 def io_read(self,port):
  assert port in (61,62,63)
  return self.sp&255 if port==61 else self.sp>>8 if port==62 else 128
 def io_write(self,port,v):
  if port==61:self.sp=(self.sp&65280)|v;self.low_sp=min(self.low_sp,self.sp)
  elif port==62:self.sp=(self.sp&255)|(v<<8)
  else:assert port==63 and v&128
 def push_byte(self,v):self.mem[self.sp]=v;self.sp-=1;self.low_sp=min(self.low_sp,self.sp)
 def pop_byte(self):self.sp+=1;return self.mem[self.sp]
 def before_step(self):
  targets={self.sym[n]:n for n in ('BarbRetainFront','BarbComposeActors','BladeBegin','BarbRowRange',
   'BarbPrepareRows','AudioRefill','BarbBloodRow','BarbComposeSpans','ComposeSpan','BarbRememberBounds')}
  name=targets.get(self.pc)
  if not name:return False
  result=None
  if name=='BarbRetainFront':
   self.events.append(('retain',));result=self.retained
   if result:
    q=self.sym['barbRetained'];self.mem[q:q+2]=((int.from_bytes(self.mem[q:q+2],'little')+1)&65535).to_bytes(2,'little')
  elif name=='BarbComposeActors':
   buffer=self.r[24];count=self.r[20];self.dirty=self.word(22)
   dirty=bytes((self.case+i*7)&3 for i in range(count));self.mem[self.dirty:self.dirty+count]=dirty
   self.events.append(('actors',buffer,count,dirty));result=self.changed
  elif name=='BladeBegin':self.events.append(('blade',))
  elif name=='BarbRowRange':self.events.append(('range',self.r[24]));result=self.first|(self.last<<8)
  elif name=='BarbPrepareRows':
   y=self.r[24];buffer=self.r[10];count=self.r[12];rows=self.word(22);left=self.word(20);right=self.word(18);cursor=self.word(16)
   dirty=bytes(self.mem[self.word(14):self.word(14)+count]);self.events.append(('prepare',y,buffer,count,dirty))
   for i in range(count):
    want=0 if self.previous_y is None else (self.previous_y+1)*17+i
    assert int.from_bytes(self.mem[cursor+i*2:cursor+i*2+2],'little')==want,('Cursor',self.label,self.case,y,i,want)
    self.mem[cursor+i*2:cursor+i*2+2]=((y+1)*17+i).to_bytes(2,'little')
   self.previous_y=y
   l,r,data=row_values(self.case,y,count)
   self.mem[left:left+count]=l;self.mem[right:right+count]=r;self.mem[rows:rows+len(data)]=data
  elif name=='AudioRefill':self.events.append(('audio',))
  elif name=='BarbBloodRow':
   y,buffer=self.r[24],self.r[22];self.events.append(('blood',y,buffer));result=int.from_bytes(blood_row(self.case,y),'little')
  elif name=='BarbComposeSpans':
   y=self.r[24];n=self.r[22];left=self.word(20);right=self.word(18);rows=self.word(16)
   count=self.events[1][2];data=bytes(self.mem[rows:rows+count*5])
   self.events.append(('spans',y,bytes(self.mem[left:left+n]),bytes(self.mem[right:right+n]),data))
  elif name=='ComposeSpan':
   count=self.events[1][2];rows=self.word(18)
   self.events.append(('span',self.r[24],self.r[22],self.r[20],bytes(self.mem[rows:rows+count*5])))
  else:self.events.append(('remember',self.r[24]))
  for r in list(range(18,28))+[30,31]:self.r[r]=(r*29+len(self.events)*17)&255
  self.r[0]=173;self.r[1]=0;self.c=1;self.z=0;self.t=1;self.s=0
  if result is not None:self.setword(24,result)
  self.pc=self.calls.pop();self.cycles+=4;return False
def load(folder,label):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Frame('three');cpu.sym=avr.symbols('three');cpu.label=label
 cpu.flash[:61440]=avr.rom_path(folder).read_bytes()[512:61952]
 return cpu
old=load(a.baseline_dir.resolve(),'old');new=load(R/'default','new');rng=random.Random(0x4652414d45)
metrics=collections.defaultdict(lambda:dict(cases=0,before_cycles=0,after_cycles=0))
max_stack=dict(old=0,new=0);slower=0;cases=0;rows_seen=0
for case in range(2000):
 s={n:bytearray(rng.randrange(256) for _ in range(v)) for n,v in SIZES.items()}
 buffer=case&1;s['back'][:]=(13696 if buffer else 0).to_bytes(2,'little')
 current=case%7;s['nextSprite'][0]=current;s['composeCount'][:]=bytes((case//7%5,case//35%5))
 s['smallSwap'][0]=case%2;s['camera'][0]=case%28
 s['endingWanted'][0]=case//5%3;s['composeEnding'][buffer]=s['endingWanted'][0] if case%4 else (s['endingWanted'][0]+1)%3
 s['bloodVersion'][0]=case&255;s['bloodDrawn'][buffer]=(case+(case%3==0))&255
 s['bloodVictim'][0]=int(case%9==0);s['bloodDrawnFrame'][buffer]=255 if case%7 else 2
 for i in range(4):s['spr'][i*6+4]=(case+i*17)%len(sizes)
 retained=int(case%17==0);changed=(0,1,3)[case//3%3]
 first,last=((0,0),(0,128),(3,3),(24,118),(118,128),(128,0),(1,4),(30,95))[case//13%8]
 expected,events,result=oracle(s,case,retained,changed,first,last)
 group='retained' if retained else 'rows' if any(e[0]=='prepare' for e in events) else 'no_rows'
 registers=[rng.randrange(256) for _ in range(32)];registers[1]=0
 for cpu in (old,new):
  cpu.mem[:]=bytes([165])*65536;cpu.r[:]=registers
  for n,v in s.items():cpu.mem[cpu.sym[n]:cpu.sym[n]+len(v)]=v
  expected_memory=bytearray(cpu.mem)
  for n,v in expected.items():expected_memory[cpu.sym[n]:cpu.sym[n]+len(v)]=v
  cpu.sp=0x10ff-case%128;start_sp=cpu.sp;cpu.low_sp=cpu.sp;cpu.stack=[];cpu.calls=[];cpu.cycles=0;cpu.events=[]
  cpu.case=case;cpu.retained=retained;cpu.changed=changed;cpu.first=first;cpu.last=last;cpu.previous_y=None
  cpu.run(cpu.sym['Compose'],-1)
  assert cpu.r[24]==result and cpu.events==events,('Return/events',cpu.label,case,cpu.r[24],result,cpu.events,events)
  assert cpu.mem[256:0xf20]==expected_memory[256:0xf20],('Application memory',cpu.label,case,[(n,list(cpu.mem[cpu.sym[n]:cpu.sym[n]+v]),list(expected[n])) for n,v in SIZES.items() if cpu.mem[cpu.sym[n]:cpu.sym[n]+v]!=expected[n]])
  assert cpu.sp==start_sp and not cpu.calls and not cpu.stack and cpu.r[1]==0
  assert cpu.r[2:18]==registers[2:18] and cpu.r[28:30]==registers[28:30],('ABI',cpu.label,case)
  max_stack[cpu.label]=max(max_stack[cpu.label],start_sp-cpu.low_sp)
  metrics[group]['before_cycles' if cpu is old else 'after_cycles']+=cpu.cycles
 slower+=new.cycles>old.cycles;metrics[group]['cases']+=1;cases+=1;rows_seen+=sum(e[0]=='prepare' for e in events)
assert all(m['after_cycles']<m['before_cycles'] for m in metrics.values())
report=dict(passed=True,cases=cases,row_calls=rows_seen,metrics=dict(metrics),slower_cases=slower,
 exact_application_memory=True,exact_helper_arguments_and_order=True,exact_cursor_progress=True,
 exact_hud_and_audio_cadence=True,abi_preserved=True,maximum_explicit_stack_bytes=max_stack,
 note='Shared GCC stack prologue/epilogue retained. Helpers are ABI-clobbering stubs; real transfers and interrupts are checked natively.',
 rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
 baseline_sha256=hashlib.sha256(avr.rom_path(a.baseline_dir).read_bytes()).hexdigest())
(R/'build/asm-frame-check.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
