"""Independent linked C/assembly audio-producer comparison, strict 18/17 SPI.

Compare logical cursor values, all public ring/control bytes and live API
results. The new private cursor packing is intentionally different. C remains
the oracle; descriptor reads may omit only the two never-used seed bytes.
"""
import argparse,json,sys,struct,random,hashlib
from pathlib import Path
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/audio');p.add_argument('--quick',action='store_true');p.add_argument('--reference',type=Path);args=p.parse_args();O=args.build.resolve();B=args.reference.resolve() if args.reference else O.parent/'c-reference' if (O.parent/'c-reference/SFA2-walk.bin').exists() else R/'build/assembly/transport'
source=(R/'tools/check_asm_compositor.py').read_text().split("rom=(O/'SFA2-walk.bin')")[0]
PUBLIC={'audio_music_ring':192,'audio_sfx_ring':192,'audio_music_head':1,'audio_music_tail':1,'audio_sfx_head':2,'audio_sfx_tail':2,'audio_music_underruns':1,'audio_sfx_underruns':2,'audio_music_eof':1,'audio_sfx_eof':2,'audio_music_reset_at':1,'audio_music_reset_pending':1,'spiram_adpcm_music_active':1,'spiram_adpcm_music_volume':1,'spiram_adpcm_music_loop':1,'spiram_adpcm_music_accumulator':1,'spiram_adpcm_music_adpcm_state':1,'spiram_adpcm_music_boundary_pending':1,'spiram_adpcm_sfx_active':2,'spiram_adpcm_sfx_volume':2,'spiram_adpcm_sfx_pending_volume':2,'spiram_adpcm_sfx_accumulator':2,'spiram_adpcm_sfx_adpcm_state':2,'audio_sfx_packed1':1,'audio_boundaries':2,'audio_effects':2,'audio_sfx_last':1,'audio_sfx_lane':1,'audio_sfx_current':2,'audio_sfx_request':1,'music_first':1,'music_end':1,'music_loop':1,'producer_segment':1}
meta=json.loads((O/'assets.json').read_text());seed=random.Random(1817).randbytes(4*1024*1024)
def load(folder):
 archive=(folder/'SFA2.DAT').read_bytes();local_meta=json.loads((folder/'assets.json').read_text())
 saved=sys.argv;sys.argv=['check_asm_compositor.py','--build',str(folder)];g={'__file__':str(R/'tools/check_asm_compositor.py')};exec(source,g);sys.argv=saved;g['rom']=(folder/'SFA2-walk.bin').read_bytes();base=g['CPU']
 class AudioCPU(base):
  def io_read(self,port):
   sp=0x10ff-len(self.stack)-2*len(self.calls)
   if port==0x3d:return sp&255
   if port==0x3e:return sp>>8
   return super().io_read(port)
  def before_step(self):
   super().before_step();_,op,arg,_=self.code[self.pc]
   if op=='push':self.mem[0x10ff-len(self.stack)-2*len(self.calls)]=self.r[int(arg.strip()[1:])]
   if op=='pop':self.stack[-1]=self.mem[0x1100-len(self.stack)-2*len(self.calls)]
   if op in ('brpl','brmi'):
    # GCC's variable-shift loop branches on DEC's N flag. The shared narrow
    # AVR model tracks S, not N; derive N from that exact preceding result.
    _,previous,operand,_=self.code[self.pc-2];assert previous=='dec'
    negative=bool(self.r[int(operand.strip()[1:])]&128)
    size,_,_,target=self.code[self.pc]
    taken=negative==(op=='brmi');self.pc=target if taken else self.pc+size;self.cycles+=2 if taken else 1
   if self.pc==self.sym['AudioRead']:
    n=self.word(18);address=self.word(22)|(self.word(24)<<16);self.reads.append((address,n))
    # A consumer interrupt can free more space during SPI. It cannot make the
    # producer's already sampled free-space bound unsafe.
    if self.interleave and len(self.reads)%2:
     for slot,size in enumerate((192,96,96)):
      name='audio_music_tail' if not slot else 'audio_sfx_tail';head='audio_music_head' if not slot else 'audio_sfx_head';active='spiram_adpcm_music_active' if not slot else 'spiram_adpcm_sfx_active';index=0 if not slot else slot-1;at=self.sym[name]+index
      if self.mem[self.sym[active]+index] and self.mem[at]!=self.mem[self.sym[head]+index]:self.mem[at]=(self.mem[at]+1)%size
  def get(self,name,n=1):return bytes(self.mem[self.sym[name]:self.sym[name]+n])
  def put(self,name,value,index=0):self.mem[self.sym[name]+index:self.sym[name]+index+len(value)]=bytes(value)
  def cursors(self):
   if self.packed:
    a=self.get('audio_producer_cursors',18);return [(int.from_bytes(a[n:n+3],'little'),int.from_bytes(a[n+3:n+6],'little'))for n in range(0,18,6)]
   return [(int.from_bytes(self.get('music_pos',4),'little'),int.from_bytes(self.get('music_left',4),'little'))]+[(int.from_bytes(self.get('sfx_pos',8)[i*4:i*4+4],'little'),int.from_bytes(self.get('sfx_left',4)[i*2:i*2+2],'little'))for i in range(2)]
  def set_cursor(self,slot,address,left):
   if self.packed:self.put('audio_producer_cursors',address.to_bytes(3,'little')+left.to_bytes(3,'little'),slot*6)
   elif not slot:self.put('music_pos',address.to_bytes(4,'little'));self.put('music_left',left.to_bytes(4,'little'))
   else:self.put('sfx_pos',address.to_bytes(4,'little'),(slot-1)*4);self.put('sfx_left',left.to_bytes(2,'little'),(slot-1)*2)
  def fresh(self):
   self.selected=False;self.stack=[];self.calls=[];self.reset();self.mem[:]=bytes(65536);self.reads=[];self.interleave=False
   start=self.sym['__data_start'];end=self.sym['__data_end'];load=self.sym['__data_load_start'];self.mem[start:end]=self.flash[load:load+end-start]
   self.put('music_first',[104]);self.put('music_end',[108]);self.put('music_loop',[104]);self.put('producer_segment',[104]);self.put('walk_ready',[0])
   for i in range(3):self.set_cursor(i,0x10000+i*0x10000,0)
  def snapshot(self):return ({k:self.get(k,n)for k,n in PUBLIC.items()},self.cursors())
  def api(self,name,*values):
   self.reads=[];self.cycles=0;self.ready=0;self.last_out=None;self.r[1]=0
   if values:self.r[24]=values[0]
   if len(values)>1:self.r[22]=values[1]
   self.run(self.sym[name],-1);self.abi();return self.r[24]
 c=AudioCPU();c.sym=g['sym'];c.packed='audio_producer_cursors' in c.sym;c.ram[:]=seed
 # Actual boot-loaded descriptors exercise the shipping bank format. Other
 # sample bytes have a deterministic pattern shared by both implementations.
 for disk,spi,n in local_meta['boot_plan']:c.ram[spi:spi+n]=archive[disk:disk+n]
 at=local_meta['archive_audio_directory'];n=local_meta['boot_directory_bytes'];c.ram[0x3cf000:0x3cf000+n]=archive[at:at+n]
 return c
old,new=load(B),load(O);rng=random.Random(300);cases=0;total=[0,0]
# Every shipping descriptor obeys the physical 4 MiB address bound used by
# the packed representation. All possible scaled lengths fit in three bytes.
for i in range(len(meta['audio_segments'])):
 address,quads=struct.unpack_from('<IH',new.ram,0x3cf000+i*6);assert address+quads*4<=0x400000
for i in range(len(meta['audio_sfx_clips'])):
 address,pairs=struct.unpack_from('<IH',new.ram,meta['audio_descriptor_offset']+i*8);assert address+((pairs*2)&65535)<=0x400000

def equal(label):
 a,b=old.snapshot(),new.snapshot()
 if a!=b:raise AssertionError((label,{k:(a[0][k].hex(),b[0][k].hex())for k in PUBLIC if a[0][k]!=b[0][k]},a[1],b[1]))
for track in list(range(24))+[255]:
 for c in (old,new):c.fresh();c.api('AudioSelectTrack',track)
 equal(('select',track));cases+=1
for slot,size in enumerate((192,96,96)):
 heads=sorted({0,1,15,16,size//2,size-2,size-1})
 for head in heads:
  for free in sorted({0,1,2,15,16,31,size//2,size-2,size-1}):
   for left in [0,1,2,15,16,size-head,size-head+1,255,256,65535]:
    for c in (old,new):
     c.fresh();name='audio_music_head' if not slot else 'audio_sfx_head';tail='audio_music_tail' if not slot else 'audio_sfx_tail';index=0 if not slot else slot-1
     c.put(name,[head],index);c.put(tail,[(head+free+1)%size],index);c.put('spiram_adpcm_music_active' if not slot else 'spiram_adpcm_sfx_active',[1],index);c.set_cursor(slot,0x10000+slot*0x10000+head,left)
     c.interleave=bool(cases&1);c.api('AudioRefill');total[int(c.packed)]+=c.cycles
    equal(('refill',slot,head,free,left));assert old.reads==new.reads,('SPI',old.reads,new.reads);cases+=1
# Boundary paths: loop/no-loop, segment 255's promoted next index, reset flags.
for segment,end,loop in [(104,108,104),(107,108,104),(107,108,255),(255,108,104)]:
 for left in (1,4,31,191):
  for c in (old,new):
   c.fresh();c.put('producer_segment',[segment]);c.put('music_end',[end]);c.put('music_loop',[loop]);c.set_cursor(0,0xfff0,left);c.api('AudioRefill')
  equal(('boundary',segment,end,loop,left));cases+=1
for lane in (0,1):
 for effect in ([0,1,2,20,60,123,124,255] if args.quick else range(256)):
  for active in (0,1,2):
   results=[]
   for c in (old,new):
    c.fresh();c.put('audio_effects',[255,255]);c.put('spiram_adpcm_sfx_active',[active],lane);results.append(c.api('AudioEffectOn',lane,effect))
   assert results[0]==results[1],('Effect result',lane,effect,active,results)
   equal(('effect',lane,effect,active));cases+=1
for lane in (0,1):
 for c in (old,new):
  c.fresh();c.set_cursor(lane+1,0x250000,10000);c.put('spiram_adpcm_sfx_active',[2],lane);c.put('spiram_adpcm_sfx_volume',[192],lane);c.put('audio_sfx_head',[90],lane);c.put('audio_sfx_tail',[5],lane);c.put('audio_sfx_eof',[1,1]);c.put('spiram_adpcm_sfx_pending_volume',[127,159]);c.put('spiram_adpcm_sfx_accumulator',[6,195]);c.put('spiram_adpcm_sfx_adpcm_state',[77,35]);c.api('AudioCancel',lane)
 equal(('cancel',lane));cases+=1
for track in (0,18,19,20,21,22,23,255):
 for c in (old,new):c.fresh();c.api('AudioSelectTrack',track);c.api('AudioStart')
 equal(('start',track));cases+=1
# Preserve the original AVR's 16-bit SFX length scaling even for a descriptor
# whose doubled pairs overflow; music quads intentionally scale to 32 bits.
for pairs in (0,1,32767,32768,65535):
 saved=[]
 for c in (old,new):
  at=meta['audio_descriptor_offset'];saved.append(bytes(c.ram[at:at+8]));c.ram[at:at+8]=struct.pack('<IHBB',0x1fff0,pairs,0,0)
 for c in (old,new):c.fresh();c.api('AudioEffectOn',0,0)
 equal(('SFX pair scaling',pairs));cases+=1
 for c,data in zip((old,new),saved):c.ram[meta['audio_descriptor_offset']:meta['audio_descriptor_offset']+8]=data
for quads in (0,1,16383,16384,65535):
 saved=[]
 for c in (old,new):
  at=0x3cf000+104*6;saved.append(bytes(c.ram[at:at+6]));c.ram[at:at+6]=struct.pack('<IH',0xffff0,quads)
 for c in (old,new):c.fresh();c.api('AudioStart')
 equal(('Music quad scaling',quads));cases+=1
 for c,data in zip((old,new),saved):c.ram[0x3cf000+104*6:0x3cf000+105*6]=data
# Stop includes the real event scheduler's reset of requests/announcer state.
for c in (old,new):
 c.fresh();c.set_cursor(0,0x12345,12000);c.set_cursor(1,0x22222,100);c.set_cursor(2,0x33333,200);c.put('spiram_adpcm_music_active',[1]);c.put('spiram_adpcm_music_volume',[192]);c.put('spiram_adpcm_sfx_volume',[192,128]);c.put('spiram_adpcm_sfx_active',[1,2]);c.api('AudioStop')
equal('stop');cases+=1
# Exercise the scheduler's inlined C service against the assembly service,
# including 16-bit counter rollover and a pending flag set only once.
for pending in (0,1):
 for counter in (0,1,255,256,65535):
  for c in (old,new):
   c.fresh();c.put('audio_boundaries',counter.to_bytes(2,'little'));c.put('spiram_adpcm_music_boundary_pending',[pending]);c.api('AudioTick')
  equal(('boundary service',pending,counter));cases+=1
for effect in (0,1,20,123,124,255):
 results=[]
 for c in (old,new):
  c.fresh();results.append(c.api('AudioEffectOn',0,effect) if not c.packed else c.api('AudioEffect',effect))
 assert results[0]==results[1]
 equal(('effect wrapper',effect));cases+=1
report=dict(passed=True,cases=cases,public_rings_and_flags_exact=True,private_cursor_values_exact=True,segment_loop_and_eof=True,consumer_interleaving=True,abi_preserved=True,c_refill_cycles=total[0],asm_refill_cycles=total[1],code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'audio-producer-assembly-checks.json').write_text(json.dumps(report,indent=2));print(json.dumps(report))
