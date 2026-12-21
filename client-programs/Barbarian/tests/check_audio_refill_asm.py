"""Compare the linked FIFO producer with the old AVR C and an independent oracle.

SPI/raster calls clobber every caller-saved register. Optional consumer steps
at raster waits exercise head publication while interrupts advance the tails.
SID synthesis is a handoff: compare the real old/new readiness decisions, then
leave its unchanged packet/synth implementation to complete native DAC tests.
"""
from pathlib import Path
import argparse,hashlib,json,random,re
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
if (R/'data/sfx-huff-dir.inc').exists():
 import subprocess,sys
 print('Compressed producer: running the linked Huffman/FIFO oracle instead of the historical raw-copy comparison',flush=True)
 subprocess.run([sys.executable,str(R/'tests/check_sfx_huffman.py')],check=True)
 raise SystemExit(0)
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path,default=R/'build/asm-refill-before');a=p.parse_args()
bank=(R/'data/BARB-SND.DAT').read_bytes()[:50609]
sizes=dict(position=4,remaining=4,start=4,length=4,repeat=2,head=2,tail=2,eof=2,ring=192,
 enabled=1,busy=1,fault=1,active=1,music_head=1,music_tail=1,graphics_busy=1)
old_names=dict(position='positions',remaining='remaining',start='starts',length='lengths',repeat='repeats',
 head='audio_sfx_head',tail='audio_sfx_tail',eof='audio_sfx_eof',ring='audio_sfx_ring',enabled='sidEnabled',
 busy='sidBusy',fault='sidFault',active='spiram_adpcm_music_active',music_head='audio_music_head',music_tail='audio_music_tail',graphics_busy='walk_busy')
new_names=old_names|dict(position='barbAudioPositions',remaining='barbAudioRemaining',start='barbAudioStarts',
 length='barbAudioLengths',repeat='barbAudioRepeats',enabled='barbSidEnabled',busy='barbSidBusy',fault='barbSidFault')
class Producer(avr.AVR):
 def io_read(self,port):
  assert port in (61,62,63),('Unexpected IO read',port)
  return self.sp&255 if port==61 else self.sp>>8 if port==62 else 128
 def io_write(self,port,value):
  assert port in (61,62,63),('Unexpected IO write',port)
  if port==61:self.sp=(self.sp&65280)|value
  elif port==62:self.sp=(self.sp&255)|(value<<8)
  else:assert value&128,'Stack-frame update did not restore interrupts'
 def push_byte(self,value):
  self.mem[self.sp]=value;self.sp-=1;self.low_sp=min(self.low_sp,self.sp)
 def pop_byte(self):
  self.sp+=1;return self.mem[self.sp]
 def before_step(self):
  if self.pc==self.music_body:
   self.music_calls+=1
   if self.epilogue is None:
    self.cycles+=4;return True
   self.pc=self.epilogue
  if self.pc not in (self.sym['AudioBusWait'],self.sym['SpiRamReadInto']):return False
  if self.pc==self.sym['AudioBusWait']:
   n=self.word(24);assert 0<n<=32 and not self.mem[self.addr['graphics_busy']]
   self.waits.append(n)
   consume_memory(self.mem,self.addr,self.consume)
  else:
   address=self.word(22);dest=self.word(20);n=self.word(18)
   assert self.r[24]==1 and 0<n<=32 and address+n<=len(bank)
   assert self.mem[self.addr['graphics_busy']]==1
   offset=dest-self.addr['ring'];assert 0<=offset and offset+n<=192
   assert offset//96==(offset+n-1)//96,'SPI burst crossed a FIFO boundary'
   assert self.mem[self.addr['head']+offset//96]==offset%96,'Head published before bytes were filled'
   assert self.waits[-1]==n
   self.reads.append((address,n,offset));self.mem[dest:dest+n]=bank[address:address+n]
   # The game-local stock transfer raises CS, then releases the graphics lock.
   self.mem[self.addr['graphics_busy']]=0
  for reg in list(range(18,28))+[30,31]:self.r[reg]=(reg*23+len(self.reads)*7)&255
  self.r[0]=197;self.r[1]=0;self.c=1;self.z=0;self.s=0;self.t=1
  self.pc=self.calls.pop();self.cycles+=4
  return False
def load(folder,names,old):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Producer('three');cpu.sym={v[-1]:int(v[0],16)&65535 for line in (folder/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
 cpu.addr={k:cpu.sym[v] for k,v in names.items()};cpu.flash[:61440]=avr.rom_path(folder).read_bytes()[512:61952]
 cpu.epilogue=None
 if old:
  body=[pc for pc,ins in cpu.code.items() if cpu.sym['AudioRefill']<=pc<cpu.sym['AudioPlay'] and ins[1]=='lds' and int(ins[2].split(',')[1],0)==cpu.sym['sidDiskBusy']]
  assert len(body)>=1;cpu.music_body=min(body)
  epi=[pc for pc,ins in cpu.code.items() if cpu.sym['AudioRefill']<=pc<cpu.sym['AudioPlay'] and ins[1:3]==('adiw','r28, 0x08')]
  assert len(epi)==1,epi;cpu.epilogue=epi[0]
 else:cpu.music_body=cpu.sym['AudioRefillMusic']
 return cpu
def consume_memory(mem,addr,n):
 for i in (0,1):
  head=mem[addr['head']+i];tail=mem[addr['tail']+i]
  mem[addr['tail']+i]=(tail+min(n,(head-tail)%96))%96
def music_needed(state):
 return int(bool(state['enabled'][0] and not state['busy'][0] and not state['fault'][0] and
  (not state['active'][0] or (state['music_head'][0]-state['music_tail'][0])%192<160)))
def oracle(state,consume):
 s={k:bytearray(v) for k,v in state.items()};reads=[];waits=[]
 def word(key,i):return int.from_bytes(s[key][2*i:2*i+2],'little')
 def put(key,i,value):s[key][2*i:2*i+2]=(value&65535).to_bytes(2,'little')
 for i in (0,1):
  head=s['head'][i];free=(s['tail'][i]-head-1)%96
  if free<32:continue
  while free and word('remaining',i):
   n=min(96-head,free,word('remaining',i),32);waits.append(n)
   for j in (0,1):s['tail'][j]=(s['tail'][j]+min(consume,(s['head'][j]-s['tail'][j])%96))%96
   pos=word('position',i);offset=i*96+head
   reads.append((pos,n,offset));s['ring'][offset:offset+n]=bank[pos:pos+n]
   head=(head+n)%96;s['head'][i]=head
   put('position',i,pos+n);put('remaining',i,word('remaining',i)-n);free-=n
   if not word('remaining',i):
    if s['repeat'][i]:put('position',i,word('start',i));put('remaining',i,word('length',i))
    else:s['eof'][i]=1
 return s,reads,waits
old=load(a.baseline_dir.resolve(),old_names,True);new=load(R/'default',new_names,False)
rng=random.Random(0x4649464f);metrics={k:dict(cases=0,timed_cases=0,before_cycles=0,after_cycles=0) for k in ('all','idle','pending','gate')}
def check(state,consume,group):
 expected,reads,waits=oracle(state,consume);need=music_needed(expected)
 registers=[rng.randrange(256) for _ in range(32)];registers[1]=0
 for cpu in (old,new):
  cpu.mem[:]=bytes([165])*65536;cpu.r[:]=registers
  for name,value in state.items():cpu.mem[cpu.addr[name]:cpu.addr[name]+len(value)]=value
  expected_mem=bytearray(cpu.mem)
  for name,value in expected.items():expected_mem[cpu.addr[name]:cpu.addr[name]+len(value)]=value
  cpu.sp=0x10ff;cpu.low_sp=cpu.sp;cpu.stack=[];cpu.calls=[];cpu.cycles=0
  cpu.waits=[];cpu.reads=[];cpu.music_calls=0;cpu.consume=consume
  cpu.run(cpu.sym['AudioRefill'],-1)
  assert cpu.sp==0x10ff and cpu.r[2:18]==registers[2:18] and cpu.r[28:30]==registers[28:30] and cpu.r[1]==0,('ABI',group)
  assert not cpu.stack and not cpu.calls
  assert cpu.mem[256:0xf24]==expected_mem[256:0xf24],('Memory',group,[(n,list(cpu.mem[cpu.addr[n]:cpu.addr[n]+sizes[n]]),list(expected[n])) for n in sizes if cpu.mem[cpu.addr[n]:cpu.addr[n]+sizes[n]]!=expected[n]])
  assert cpu.reads==reads and cpu.waits==waits and cpu.music_calls==need,('Transfers/handoff',cpu is old,group,cpu.reads,reads,cpu.music_calls,need,{k:list(state[k]) for k in ('enabled','busy','fault','active','music_head','music_tail')})
 if group=='idle':assert new.low_sp==0x10ff,'Idle producer touched the stack'
 for name in ('all',group):
  m=metrics[name];m['cases']+=1
  # Work handoffs stop before the real synth body. Its C stack-frame cost is
  # deliberately outside this comparison; time only calls that truly return.
  if not need:
   m['timed_cases']+=1;m['before_cycles']+=old.cycles;m['after_cycles']+=new.cycles
def fixture(case,head,tail):
 state={k:bytearray(n) for k,n in sizes.items()};state['ring'][:]=bytes(rng.randrange(256) for _ in range(192))
 for i in (0,1):
  start=1000+i*2000;length=(1,7,31,32,33,95,96,513)[(case+i)%8]
  remaining=(0,length,max(1,length//2))[(case+i)%3]
  position=start+length-remaining
  for key,value in (('position',position),('remaining',remaining),('start',start),('length',length)):
   state[key][i*2:i*2+2]=value.to_bytes(2,'little')
  state['head'][i]=head if not i else (head*7+case)%96
  state['tail'][i]=tail if not i else (tail*3+case)%96
  state['repeat'][i]=int(case%5==0);state['eof'][i]=(case+i)&1
 return state
case=0
for head in range(96):
 for tail in range(96):
  state=fixture(case,head,tail);check(state,0,'pending');case+=1
for i in range(384):check(fixture(i,rng.randrange(96),rng.randrange(96)),i%4,'pending')
for i in range(384):
 state=fixture(i,rng.randrange(96),rng.randrange(96));state['remaining'][:]=bytes(4)
 check(state,0,'idle')
for flags in range(16):
 for ready in (0,1,31,95,159,160,161,191):
  for tail in (0,1,95,159,191):
   state=fixture(flags+ready,0,0);state['remaining'][:]=bytes(4)
   for key,bit in (('enabled',0),('busy',1),('fault',2),('active',3)):state[key][0]=(flags>>bit)&1
   state['music_tail'][0]=tail;state['music_head'][0]=(tail+ready)%192
   check(state,0,'gate')
assert metrics['idle']['after_cycles']<metrics['idle']['before_cycles']
assert metrics['pending']['after_cycles']<metrics['pending']['before_cycles']
report=dict(passed=True,cases=metrics['all']['cases'],all_head_tail_pairs=9216,consumer_interleavings=384,
 exact_memory=True,exact_spi_bursts=True,exact_repeat_eof=True,exact_music_handoff=True,abi_preserved=True,
 idle_without_stack=True,maximum_burst=32,head_published_after_bytes=True,metrics=metrics,
 music_work_handoffs=metrics['gate']['cases']-metrics['gate']['timed_cases'],
 timing_note='Cycle totals cover returning calls only; SID-work handoffs and real SPI/raster/IRQ execution are excluded.',
 baseline_sha256=hashlib.sha256(avr.rom_path(a.baseline_dir).read_bytes()).hexdigest(),
 rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest())
(R/'build/audio-refill-asm-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print(json.dumps(report,indent=2))
