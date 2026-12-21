"""Execute the linked compressed effect producer with hostile SPI callees.

Every head/tail pair, EOF/repeat and consumption at raster waits are covered.
Expected PCM bytes are regenerated independently from the immutable old bank.
"""
from pathlib import Path
import argparse,hashlib,json,random,sys
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tools'))
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path);p.add_argument('--output',type=Path,default=R/'build/vsync-audio/huffman.json');args=p.parse_args()
from build_sfx_vsync import assets
bank,rows,raws=assets();assert bank==(R/'data/BARB-SFX.DAT').read_bytes()
avr.artifact=lambda p,s:R/'default'/('Barbarian'+s)
sym=avr.symbols('three')
class Producer(avr.AVR):
 def before_step(self):
  sym=self.sym
  assert self.code[self.pc][1] not in ('cli','sei')
  if self.pc==sym['AudioReadSfx']:
   self.unpublished=(self.r[2],self.r[3])
  if self.pc==sym['AudioRefillMusic']:
   self.pc=self.calls.pop() if self.calls else -1;self.cycles+=4;return False
  if self.pc not in (sym['AudioBusWait'],sym['SpiRamReadInto']):return False
  slot,head=self.unpublished
  assert self.mem[sym['audio_sfx_head']+slot]==head,'Head published before decode completed'
  if self.pc==sym['AudioBusWait']:
   assert not self.mem[sym['walk_busy']]
   assert 0<self.word(24)<=16
   for i in (0,1):
    h=self.mem[sym['audio_sfx_head']+i];t=self.mem[sym['audio_sfx_tail']+i]
    self.mem[sym['audio_sfx_tail']+i]=(t+min(self.consume,(h-t)%96))%96
  else:
   pos,n,dest=self.word(22),self.word(18),self.word(20)
   assert self.r[24]==1 and n==16 and dest==sym['audioHuffCache']
   assert self.mem[sym['walk_busy']]==1
   self.mem[dest:dest+n]=(bank+bytes(16))[pos:pos+n];self.mem[sym['walk_busy']]=0
  for reg in [0,*range(18,28),30,31]:self.r[reg]=(reg*37+self.cycles)&255
  self.r[1]=0;self.c=1;self.z=0;self.n=0;self.s=0;self.t=1
  self.pc=self.calls.pop();self.cycles+=4
  return False
 def io_read(self,p):raise AssertionError(('unexpected IO',p))
 def io_write(self,p,v):raise AssertionError(('unexpected IO',p))
cpu=Producer('three');cpu.sym=sym;cpu.flash[:61440]=(R/'default/BARBARIN.UZE').read_bytes()[512:61952]
old=None;before_cycles=after_cycles=decoded_bytes=0
if args.baseline_dir:
 folder=args.baseline_dir.resolve();avr.artifact=lambda p,s:folder/('Barbarian'+s)
 old=Producer('three');old.sym=avr.symbols('three');old.flash[:61440]=avr.rom_path(folder).read_bytes()[512:61952]
 for name,address in sym.items():
  if 0x100<=address<=0x10ff and name in old.sym:assert old.sym[name]==address,('RAM layout changed',name)
rng=random.Random(262);cases=0
names={'position':'barbAudioPositions','remaining':'barbAudioRemaining','start':'barbAudioStarts','length':'barbAudioLengths','repeat':'barbAudioRepeats','head':'audio_sfx_head','tail':'audio_sfx_tail','eof':'audio_sfx_eof','left':'audioHuffLeft','ring':'audio_sfx_ring'}
def put(name,value,i=0,width=1):cpu.mem[sym[names[name]]+i*width:sym[names[name]]+(i+1)*width]=value.to_bytes(width,'little')
def get(name,i=0,width=1):return int.from_bytes(cpu.mem[sym[names[name]]+i*width:sym[names[name]]+(i+1)*width],'little')
for case in range(9600):
 h,t=(divmod(case,96) if case<9216 else (rng.randrange(96),rng.randrange(96)))
 if True:
  cpu.mem[:]=bytes(65536);cpu.r[:]=[rng.randrange(256) for _ in range(32)];cpu.r[1]=0;saved=cpu.r[:]
  cpu.calls=[];cpu.stack=[];cpu.cycles=0;cpu.consume=0 if case<9216 else 1+case%3;expected=[]
  for lane in (0,1):
   row=rows[(h+t+lane)%24];raw=raws[(h+t+lane)%24]
   # Decode a varying prefix independently to seed partial-byte carry state.
   prefix=(h*7+t+lane)%19;bitpos=0;packed=bank[row['start']:row['start']+row['stored']]
   def bit():
    global bitpos
    value=(packed[bitpos//8]>>(bitpos%8))&1;bitpos+=1;return value
   for _ in range(prefix*4):
    if bit() and bit():bit()
   consumed=(bitpos+7)//8;left=consumed*8-bitpos
   head=(h+lane*17)%96;tail=(t+lane*31)%96;free=(tail-head-1)%96
   remain=(1,7,16,31,33,80)[(h+t+lane)%6];repeat=(h+t+lane)%5==0
   for name,value in [('position',row['start']+consumed),('remaining',remain),('start',row['start']),('length',row['decoded'])]:put(name,value,lane,2)
   for name,value in [('head',head),('tail',tail),('repeat',repeat),('left',left)]:put(name,value,lane)
   cpu.mem[sym['audioHuffLeft']+2+lane]=(packed[consumed-1]>>(8-left)) if left else 0
   data=raw[prefix:prefix+remain];length=0 if free<32 else min(free,remain) if not repeat else free
   target=(data+raw*((96//len(raw))+1))[:length]
   expected.append((head,tail,target,remain,repeat,row,prefix))
  initial=bytes(cpu.mem) if old else None
  cpu.run(sym['AudioRefill'],-1)
  if old:
   old.mem[:]=initial;old.r[:]=saved;old.stack=[];old.calls=[];old.cycles=0;old.consume=cpu.consume
   old.run(old.sym['AudioRefill'],-1)
   assert old.mem==cpu.mem and old.r[2:18]==saved[2:18] and old.r[28:30]==saved[28:30] and old.r[1]==0 and not old.stack and not old.calls,('Baseline mismatch',h,t)
  produced=0
  assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0 and not cpu.calls and not cpu.stack
  for lane,(head,tail,target,remain,repeat,row,prefix) in enumerate(expected):
   if cpu.consume:
    length=(get('head',lane)-head)%96
    raw=raws[(h+t+lane)%24];target=(raw[prefix:prefix+remain]+raw)[:length]
   produced+=len(target)
   assert get('head',lane)==(head+len(target))%96,(h,t,lane,'head')
   actual=bytes(cpu.mem[sym['audio_sfx_ring']+lane*96+(head+i)%96] for i in range(len(target)))
   assert actual==target,(h,t,lane,'data',actual,target)
   leftremain=remain-len(target)
   if leftremain<=0 and repeat:leftremain=row['decoded']+leftremain
   assert get('remaining',lane,2)==leftremain
   assert get('eof',lane)==int(not repeat and remain==len(target))
  if old:
   assert old.cycles-cpu.cycles==12*produced,(h,t,old.cycles,cpu.cycles,produced)
   before_cycles+=old.cycles;after_cycles+=cpu.cycles;decoded_bytes+=produced
  cases+=1
report=dict(passed=True,cases=cases,all_head_tail_pairs=True,repeat_eof=True,interrupt_consumption=True,caller_saved_clobbered=True,irq_masking=False,rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest())
if old:report.update(baseline_sha256=hashlib.sha256(avr.rom_path(args.baseline_dir).read_bytes()).hexdigest(),decoded_bytes=decoded_bytes,before_cpu_cycles=before_cycles,after_cpu_cycles=after_cycles,exact_cycles_saved_per_decoded_byte=12,exact_baseline_memory=True)
args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2)+'\n');print(report)
