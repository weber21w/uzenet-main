"""Compare real linked sequence dispatch with the previous C entry point.

The four deep-route callees are replaced with a clobbering ABI double for
argument/facing/stack checks. Every remaining retained fighter executes its
actual C motion logic on both sides; all canonical simulation bytes compare.
"""
import argparse,hashlib,json,random,struct,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/disk');O=p.parse_args().build.resolve();B=R/'build/assembly/session'
g={'__file__':str(R/'tools/check_audio_producer_assembly.py')};saved=sys.argv;sys.argv=['check_audio_producer_assembly.py','--build',str(O)];exec((R/'tools/check_audio_producer_assembly.py').read_text().split('old,new=load(B)')[0],g);sys.argv=saved
rng=random.Random(17813);cases=0;timing=[0,0];peaks=[0,0]
def device(folder):
 c=g['load'](folder);base=type(c)
 class Dispatch(base):
  def before_step(self):
   self.peak=max(self.peak,len(self.stack)+2*len(self.calls))
   if self.pc==self.sym['NextCommand']:
    i,a,b,d=self.r[24],self.word(22),self.word(20),self.r[18];self.events.append((i,a,b,d));result=(i^a^(b>>8)^d)&255
    for n in [0,*range(18,28),30,31]:self.r[n]=(n*73+len(self.events))&255
    self.r[24]=result;self.c=self.z=self.s=1
    if not self.calls:return True
    self.pc=self.calls.pop();self.cycles+=4
   return super().before_step()
  def setup(self,slot,identity,x,y):
   self.fresh();self.events=[];self.peak=0;self.put('game',bytes(145));self.put('game_player',[identity if not slot else 0]);self.put('game_opponent',[(identity+2)%3 if slot and identity<3 else identity if slot else 0]);self.put('game',struct.pack('<h',x),slot*10);self.put('game',struct.pack('<h',y),(slot^1)*10);self.put('game',[144,144],135);self.put('fighter_cached_tag',[255,255])
  def sequence(self,slot,pad,edge):
   self.r[24]=slot;self.setword(22,pad);self.setword(20,edge);self.cycles=0;self.ready=0;self.last_out=None;self.r[1]=0
   saved=self.r[:];self.run(self.sym['SequenceCommand'],-1)
   assert self.r[1]==0 and not self.calls and not self.stack and all(self.r[n]==saved[n]for n in[*range(2,18),28,29]),'ABI'
   table=self.sym['net_state'];count=self.flash[self.sym['net_state_count']];data=bytearray()
   for i in range(count):
    at,n=struct.unpack_from('<HB',self.flash,table+i*3);data.extend(self.mem[at:at+n])
   return self.r[24],bytes(data),self.events
 c.__class__=Dispatch;return c
old,new=device(B),device(O)
def check(slot,identity,x,y,pad,edge,reset=True):
 global cases
 result=[]
 for i,c in enumerate((old,new)):
  if reset:c.setup(slot,identity,x,y)
  result.append(c.sequence(slot,pad,edge));timing[i]+=c.cycles;peaks[i]=max(peaks[i],c.peak)
 if result[0]!=result[1]:raise AssertionError((slot,identity,x,y,pad,edge,result))
 cases+=1
for slot in range(2):
 for identity in (9,10,11,12):
  for x,y in ((-32768,32767),(32767,-32768),(-1,0),(0,-1),(0,0),(120,121),(121,120)):
   for n in range(128):check(slot,identity,x,y,rng.randrange(65536),rng.randrange(65536))
for identity in (0,1,2,3,4,6,7,8,13,15):
 for slot in range(2):
  for n in range(128):check(slot,identity,64 if n&1 else 220,220 if n&1 else 64,rng.randrange(4096),rng.randrange(4096))
  for n in range(256):check(slot,identity,64,220,rng.randrange(4096),rng.randrange(4096),reset=False)
report=dict(passed=True,cases=cases,signed_facing_and_ties=True,forwarded_parameters_exact=True,all_retained_fighter_routes=True,canonical_state_exact=True,abi_preserved=True,aggregate_cycles=timing,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'command-dispatch-assembly-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
