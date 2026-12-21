"""Linked complete SID producer versus preceding AVR C and an independent oracle.

Execute the real SidRead and, in selected cases, SidRender too. SD/SPI waits
have ABI-clobbering callbacks, optional consumer progress and nested service.
This is a foreground control/cycle test; native tests cover real IRQ timing.
"""
from pathlib import Path
import argparse,collections,hashlib,json,random,re,struct
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
if (R/'data/resident-score-layout.json').exists():
    print('SKIP: historical SD-stream producer; use check_resident_music.py and check_resident_music_native.py')
    raise SystemExit(0)
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path,required=True);a=p.parse_args()
layout=(R/'data/platform-layout.h').read_text()
BASE=int(re.search(r'#define BARB_SID_SPI_A (\d+)',layout)[1])
FILE=int(re.search(r'#define BARB_SID_FILE_OFFSET (\d+)',(R/'data/sid-music.h').read_text())[1])
GAIN=int(re.search(r'#define BARB_AUDIO_MUSIC_GAIN (\d+)',(R/'platform/audio.h').read_text())[1])
SIZES=dict(sidRemaining=2,sidHead=2,sidTail=2,sidFilePos=4,sidFileEnd=4,sidFileLoop=4,
 sidPhase=6,sidParameters=15,sidHalf=1,sidLow=1,sidBuffer=32,sidAt=1,sidCount=1,
 sidEnabled=1,sidBusy=1,sidDiskBusy=1,sidFault=1,sidDisk=96,sidLoops=2,sidPackets=2,
 audio_music_ring=192,audio_music_head=1,audio_music_tail=1,audio_music_underruns=1,
 spiram_adpcm_music_active=1,spiram_adpcm_music_volume=1,spiram_adpcm_music_accumulator=1,walk_busy=1)
params=bytearray(15);archive=bytearray();records=[]
for i in range(160):
 mask=(0,1,2,4,0x5555,0x2aaa,0x7fff,0x8000,0x8001,0xffff)[i%10]
 duration=(1,2,3,7,16,31,32,33,64,255,256,65535)[i%12]
 record=bytearray(struct.pack('<HH',duration,mask))
 for j in range(15):
  if mask>>j&1:
   # Valid voice levels and waveform flags, also exercise zero levels.
   v=((i*13+j*7)&15) if j%5==4 else (0,16,32,48)[(i+j)%4] if j%5==3 else (i*37+j*11)&255
   record.append(v)
 records.append(bytes(record));archive+=record
# A zero-duration marker is followed by a valid packet, as in streamed loops.
archive=bytes(struct.pack('<HH',0,65535)+archive)*4

def synth(s,dest,count):
 output=[]
 for _ in range(count):
  mix=0
  for i in range(3):
   p=s['sidParameters'][i*5:i*5+5]
   phase=(int.from_bytes(s['sidPhase'][i*2:i*2+2],'little')+p[0]+(p[1]<<8))&65535
   s['sidPhase'][i*2:i*2+2]=phase.to_bytes(2,'little');v=phase>>8
   if p[3]&48:
    if p[3]&16:v=((255-v if v&128 else v)<<1)&255
    mix+=((v*p[4])>>8)*2-p[4]
   else:mix+=p[4] if v>=p[2] else -p[4]
  sample=(8+(mix>>3))&255
  if not s['sidHalf'][0]:s['sidLow'][0]=sample;s['sidHalf'][0]=1
  else:output.append(s['sidLow'][0]|((sample<<4)&255));s['sidHalf'][0]=0
 s['audio_music_ring'][dest:dest+len(output)]=bytes(output)

class Oracle:
 def __init__(self,state,spi,consume,fail,reenter):
  self.s={k:bytearray(v) for k,v in state.items()};self.spi=bytearray(spi)
  self.consume=consume;self.fail=fail;self.reenter=reenter;self.events=[];self.gpio=91
 def get(self,n):return int.from_bytes(self.s[n],'little')
 def put(self,n,v):self.s[n][:]=(v&((1<<(len(self.s[n])*8))-1)).to_bytes(len(self.s[n]),'little')
 def wait(self,n):
  assert not self.get('walk_busy');self.events.append(('wait',n))
  head=self.get('audio_music_head');tail=self.get('audio_music_tail')
  self.put('audio_music_tail',(tail+min(self.consume,(head-tail)%192))%192)
 def read(self):
  at=self.get('sidAt');count=self.get('sidCount')
  if at==count:
   tail=self.get('sidTail');ready=(self.get('sidHead')-tail)&1023
   if not ready:
    self.put('sidFault',1);self.put('audio_music_underruns',1)
    self.put('spiram_adpcm_music_active',0);self.put('spiram_adpcm_music_volume',0);return 0
   n=min(32,ready,1024-tail);self.put('sidCount',n);self.put('sidAt',0)
   self.wait(n);self.events.append(('read',BASE+tail,n))
   self.s['sidBuffer'][:n]=self.spi[tail:tail+n];self.put('sidTail',(tail+n)&1023);at=0
  v=self.s['sidBuffer'][at];self.put('sidAt',at+1);return v
 def packet(self):
  for _ in range(100):
   low=self.read();self.put('sidRemaining',low|(self.read()<<8));low=self.read();mask=low|(self.read()<<8)
   if self.get('sidFault'):return False
   if not self.get('sidRemaining'):self.put('sidLoops',self.get('sidLoops')+1);continue
   for i in range(15):
    if mask>>i&1:self.s['sidParameters'][i]=self.read()
   self.put('sidPackets',self.get('sidPackets')+1);return not self.get('sidFault')
  raise AssertionError('Bad synthetic packet loop')
 def run(self):
  g=self.get;p=self.put
  if not g('sidEnabled') or g('sidBusy') or g('sidFault'):return
  if g('spiram_adpcm_music_active') and (g('audio_music_head')-g('audio_music_tail'))%192>=160:return
  if not g('sidDiskBusy') and (g('sidTail')-g('sidHead')-1)&1023>=96:
   p('sidDiskBusy',1)
   if g('sidFilePos')==g('sidFileEnd'):p('sidFilePos',g('sidFileLoop'))
   pos=g('sidFilePos');n=min(96,g('sidFileEnd')-pos,1024-g('sidHead'))
   self.events.append(('disk',FILE+pos,n))
   if self.reenter:self.run()
   if not self.fail:
    self.s['sidDisk'][:n]=archive[pos:pos+n]
    self.wait(n);head=g('sidHead');self.events.append(('write',BASE+head,n))
    self.spi[head:head+n]=self.s['sidDisk'][:n];p('sidHead',(head+n)&1023);p('sidFilePos',pos+n)
   p('sidDiskBusy',0)
  p('sidBusy',1)
  if not g('spiram_adpcm_music_active') and (g('sidHead')-g('sidTail'))&1023<512:p('sidBusy',0);return
  head=g('audio_music_head');tail=g('audio_music_tail');free=(tail-head-1)%192
  while free:
   if not g('sidRemaining') and not self.packet():break
   n=min(32,g('sidRemaining'),free*2-g('sidHalf'),(192-head)*2-g('sidHalf'))
   count=(n+g('sidHalf'))>>1;assert 0<n<=32
   self.events.append(('synth',head,n,bytes(self.s['sidParameters'])))
   synth(self.s,head,n);p('sidRemaining',g('sidRemaining')-n)
   head=(head+count)%192;p('audio_music_head',head);free-=count
  if not g('sidFault') and not g('spiram_adpcm_music_active'):
   self.gpio=136;p('spiram_adpcm_music_accumulator',128);p('spiram_adpcm_music_volume',GAIN);p('spiram_adpcm_music_active',1)
  p('sidBusy',0)

class Producer(avr.AVR):
 def io_read(self,port):
  assert port in (61,62,63)
  return self.sp&255 if port==61 else self.sp>>8 if port==62 else 128
 def io_write(self,port,v):
  if port==61:self.sp=(self.sp&65280)|v
  elif port==62:self.sp=(self.sp&255)|(v<<8)
  elif port==63:assert v&128
  else:assert port==30;self.gpio=v
 def push_byte(self,v):self.mem[self.sp]=v;self.sp-=1;self.low_sp=min(self.low_sp,self.sp)
 def pop_byte(self):self.sp+=1;return self.mem[self.sp]
 def get(self,n):return int.from_bytes(self.mem[self.sym[n]:self.sym[n]+SIZES[n]],'little')
 def put(self,n,v):self.mem[self.sym[n]:self.sym[n]+SIZES[n]]=(v&((1<<(SIZES[n]*8))-1)).to_bytes(SIZES[n],'little')
 def before_step(self):
  # GCC's shared zero-frame prologue uses CLI for the SP pair; assembly does not.
  if self.label=='new':assert self.code[self.pc][1] not in ('cli','sei')
  targets={self.sym[n]:n for n in ('SidDiskRead','AudioBusWait','SpiRamReadInto','SpiRamWriteFrom','SidRender')}
  name=targets.get(self.pc)
  if not name:return False
  if name=='SidRender' and self.real_synth:
   self.events.append(('synth',self.word(24)-self.sym['audio_music_ring'],self.r[22],
    bytes(self.mem[self.sym['sidParameters']:self.sym['sidParameters']+15])))
   # Enter only once; subsequent PCs belong to the real synth body.
   return False
  if name=='AudioBusWait':
   n=self.word(24);assert 0<n<=96 and not self.get('walk_busy');self.events.append(('wait',n))
   head=self.get('audio_music_head');tail=self.get('audio_music_tail')
   self.put('audio_music_tail',(tail+min(self.consume,(head-tail)%192))%192)
  elif name=='SidDiskRead':
   pos=self.word(22)+(self.word(24)<<16);dest=self.word(20);n=self.r[18]
   assert self.get('sidDiskBusy')==1 and not self.get('sidBusy') and dest==self.sym['sidDisk']
   assert pos==FILE+self.get('sidFilePos') and 0<n<=96 and pos-FILE+n<=len(archive)
   self.events.append(('disk',pos,n))
   if self.reenter:
    # Execute a real nested service call during the blocking FAT read.
    # Its disk gate must suppress recursion while PCM work remains permitted.
    assert self.get('sidDiskBusy')==1
    self.reentries+=1
    parent_calls=self.calls;parent_pc=self.pc;self.calls=[]
    self.run(self.sym['AudioRefillMusic'],-1)
    assert not self.calls
    self.calls=parent_calls;self.pc=parent_pc
   if not self.fail:self.mem[dest:dest+n]=archive[pos-FILE:pos-FILE+n]
  elif name in ('SpiRamReadInto','SpiRamWriteFrom'):
   address=self.word(22)+(self.r[24]<<16);dest=self.word(20);n=self.word(18);off=address-BASE
   assert self.get('walk_busy')==1 and 0<=off and off+n<=1024
   if name=='SpiRamReadInto':
    assert dest==self.sym['sidBuffer'] and self.get('sidAt')==0 and self.get('sidCount')==n and off==self.get('sidTail')
    self.mem[dest:dest+n]=self.spi[off:off+n];self.events.append(('read',address,n))
   else:
    assert dest==self.sym['sidDisk'] and self.get('sidDiskBusy')==1 and off==self.get('sidHead')
    self.spi[off:off+n]=self.mem[dest:dest+n];self.events.append(('write',address,n))
   self.put('walk_busy',0)
  else:
   assert name=='SidRender';offset=self.word(24)-self.sym['audio_music_ring'];count=self.r[22]
   assert self.get('sidBusy')==1 and self.get('audio_music_head')==offset
   s={n:bytearray(self.mem[self.sym[n]:self.sym[n]+v]) for n,v in SIZES.items()}
   self.events.append(('synth',offset,count,bytes(s['sidParameters'])))
   synth(s,offset,count)
   for n in ('audio_music_ring','sidPhase','sidHalf','sidLow'):self.mem[self.sym[n]:self.sym[n]+SIZES[n]]=s[n]
  for r in list(range(18,28))+[30,31]:self.r[r]=(r*37+len(self.events)*19)&255
  self.r[0]=211;self.r[1]=0;self.c=1;self.z=0;self.t=1;self.s=0
  if name=='SidDiskRead':self.r[24]=int(not self.fail)
  self.pc=self.calls.pop();self.cycles+=4;return False

def load(folder,label):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Producer('three');cpu.sym=avr.symbols('three');cpu.label=label
 cpu.flash[:61440]=avr.rom_path(folder).read_bytes()[512:61952]
 return cpu
old=load(a.baseline_dir.resolve(),'old');new=load(R/'default','new')
rng=random.Random(0x534652);metrics=collections.defaultdict(lambda:dict(cases=0,before_cycles=0,after_cycles=0))
def fixture(index):
 s={n:bytearray(v) for n,v in SIZES.items()}
 def put(n,v):s[n][:]=v.to_bytes(SIZES[n],'little')
 tail=(0,1,31,255,511,927,928,929,992,1023)[index%10]
 ready=(0,1,31,32,95,96,511,512,900,1023)[index//10%10]
 put('sidTail',tail);put('sidHead',(tail+ready)&1023)
 put('sidEnabled',1);put('spiram_adpcm_music_active',1);put('spiram_adpcm_music_volume',GAIN)
 put('spiram_adpcm_music_accumulator',128);put('sidRemaining',(0,1,2,31,32,33,256,65535)[index//100%8])
 head=(0,1,15,16,31,95,159,175,190,191)[index//3%10];free=(0,1,2,15,16,17,31,32,95,159,160,191)[index//7%12]
 put('audio_music_head',head);put('audio_music_tail',(head+free+1)%192)
 put('sidHalf',index&1);put('sidLow',index&15);put('sidLoops',65535 if index%11==0 else index)
 put('sidPackets',65535 if index%13==0 else index)
 put('sidFilePos',1024);put('sidFileEnd',len(archive));put('sidFileLoop',4)
 for n in ('audio_music_ring','sidDisk','sidBuffer'):s[n][:]=bytes(rng.randrange(256) for _ in s[n])
 # Buffered bytes start at a packet boundary whenever no duration remains.
 if index%3:
  n=(1,4,15,31,32)[index%5];put('sidCount',n);put('sidAt',0)
  s['sidBuffer'][:n]=archive[:n];stream_at=n
 else:stream_at=0
 spi=bytearray(1024)
 for j in range(1024):spi[(tail+j)&1023]=archive[stream_at+j]
 for i in range(3):
  s['sidParameters'][i*5:i*5+5]=bytes((rng.randrange(256),rng.randrange(256),rng.randrange(256),(0,16,32,48)[index%4],rng.randrange(16)))
  s['sidPhase'][i*2:i*2+2]=rng.randrange(65536).to_bytes(2,'little')
 return s,spi

cases=0;real_cases=0;reentry_calls=0;slower_cases=0;max_extra_cycles=0
stack_max=dict(old=0,new=0)
def check(state,spi,consume=0,fail=False,reenter=False,real=False,group='work'):
 global cases,real_cases,reentry_calls,slower_cases,max_extra_cycles
 oracle=Oracle(state,spi,consume,fail,reenter);oracle.run();registers=[rng.randrange(256) for _ in range(32)];registers[1]=0
 for cpu in (old,new):
  cpu.mem[:]=bytes([165])*65536;cpu.r[:]=registers
  for n,v in state.items():cpu.mem[cpu.sym[n]:cpu.sym[n]+len(v)]=v
  expected=bytearray(cpu.mem)
  for n,v in oracle.s.items():expected[cpu.sym[n]:cpu.sym[n]+len(v)]=v
  cpu.sp=0x10ff;cpu.low_sp=cpu.sp;cpu.calls=[];cpu.stack=[];cpu.cycles=0
  cpu.spi=bytearray(spi);cpu.consume=consume;cpu.fail=fail;cpu.reenter=reenter;cpu.real_synth=real;cpu.reentries=0
  cpu.events=[];cpu.gpio=91;cpu.run(cpu.sym['AudioRefillMusic'],-1)
  assert all(cpu.mem[cpu.sym[n]:cpu.sym[n]+v]==oracle.s[n] for n,v in SIZES.items()),('State',cpu.label,cases,[(n,list(cpu.mem[cpu.sym[n]:cpu.sym[n]+v]),list(oracle.s[n])) for n,v in SIZES.items() if cpu.mem[cpu.sym[n]:cpu.sym[n]+v]!=oracle.s[n]])
  assert cpu.mem[256:0xf80]==expected[256:0xf80],('Unexpected SRAM write',cpu.label,cases)
  assert cpu.events==oracle.events and cpu.spi==oracle.spi and cpu.gpio==oracle.gpio,('Events/SPI',cpu.label,cases,cpu.events,oracle.events)
  assert cpu.sp==0x10ff and not cpu.calls and not cpu.stack and cpu.r[1]==0
  assert cpu.r[2:18]==registers[2:18] and cpu.r[28:30]==registers[28:30],('ABI',cpu.label,cases)
  stack_max[cpu.label]=max(stack_max[cpu.label],0x10ff-cpu.low_sp)
  metrics[group]['before_cycles' if cpu is old else 'after_cycles']+=cpu.cycles
 reentry_calls+=new.reentries
 slower_cases+=new.cycles>old.cycles;max_extra_cycles=max(max_extra_cycles,new.cycles-old.cycles)
 metrics[group]['cases']+=1;cases+=1;real_cases+=real

for i in range(1200):
 s,spi=fixture(i);check(s,spi,consume=i%4,fail=i%7==0,reenter=i%13==0,real=i<60)
for flags in range(16):
 for head in (0,1,95,191):
  for ready in (0,1,159,160,161,191):
   s,spi=fixture(flags)
   for n,bit in (('sidEnabled',0),('sidBusy',1),('sidFault',2),('spiram_adpcm_music_active',3)):s[n][0]=(flags>>bit)&1
   s['audio_music_head'][0]=head;s['audio_music_tail'][0]=(head-ready)%192
   check(s,spi,group='gates')
for i in range(160):
 s,spi=fixture(i*31)
 if i%4==0:s['sidDiskBusy'][0]=1
 if i%4==1:s['sidFilePos'][:]=len(archive).to_bytes(4,'little')
 if i%4==2:s['sidFileEnd'][:]=(1024+i%96+1).to_bytes(4,'little')
 if i%4==3:s['spiram_adpcm_music_active'][0]=0
 check(s,spi,consume=i%3,fail=i%5==0,real=i<20,group='boundaries')
assert metrics['work']['after_cycles']<metrics['work']['before_cycles']
assert reentry_calls>0
report=dict(passed=True,cases=cases,real_synth_cases=real_cases,metrics=dict(metrics),
 nested_service_calls=reentry_calls,slower_cases=slower_cases,maximum_extra_cycles=max_extra_cycles,
 maximum_explicit_stack_bytes=stack_max,stack_note='Explicit pushes/frames only; the focused AVR model tracks return addresses separately.',
 exact_state=True,exact_whole_application_memory=True,exact_spi_and_call_order=True,
 exact_pcm=True,abi_preserved=True,interrupts_enabled_in_assembly=True,
 note='Bus calls are stubbed, with consumer progress, actual nested producer calls and ABI clobbering. Native tests cover actual IRQ timing.',
 rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
 baseline_sha256=hashlib.sha256(avr.rom_path(a.baseline_dir).read_bytes()).hexdigest())
(R/'build/asm-sid-refill-check.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
