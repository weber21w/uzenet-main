"""Linked assembly pad/haptics equivalence against the last verified C build."""
import argparse,json,random
from pathlib import Path
import audio_avr_model as avr
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/kernel');args=p.parse_args();O=args.build.resolve();B=R/'build/spi18/final'
class Device(avr.AVR):
 def __init__(self,folder):
  avr.artifact=lambda profile,suffix:folder/('SFA2-walk'+suffix)
  super().__init__('probe');self.sym={v[-1]:int(v[0],16)&65535 for l in (folder/'SFA2-walk.sym').read_text().splitlines() if len(v:=l.split()) in (3,4)}
  data=(folder/'SFA2-walk.bin').read_bytes();self.flash[:len(data)]=data
  self.request='haptic_request' if 'haptic_request' in self.sym else 'request';self.remaining='haptic_remaining' if 'haptic_remaining' in self.sym else 'remaining'
  self.pad_mode=False;self.index=16;self.connected=(1,1);self.pads=(0,0);self.bits=[];self.edges=[]
 def before_step(self):
  if self.pad_mode:
   bits=sum((0 if self.connected[i] and (self.index>=16 or self.pads[i]&(1<<self.index)) else 1)<<i for i in range(2))
   self.mem[0x20]=bits
  _,op,arg,_=self.code[self.pc]
  while op=='lpm' and not arg:
   self.r[0]=self.flash[self.word(30)];self.cycles+=3;self.pc+=2
   _,op,arg,_=self.code[self.pc]
 def io_read(self,port):return self.mem[32+port]
 def io_write(self,port,value):self.mem[32+port]=value
 def io_bit(self,port,bit,value):
  if port!=2:return
  self.edges.append((self.cycles,bit,value))
  if self.pad_mode:
   if bit==2 and not value:self.index=0
   if bit==3 and value:self.index+=1
  elif bit==3 and value:self.bits.append((self.mem[0x22]>>2)&1)
 def get(self,name,n=1):return bytes(self.mem[self.sym[name]:self.sym[name]+n])
 def put(self,name,v):self.mem[self.sym[name]:self.sym[name]+len(v)]=bytes(v)
 def run_fn(self,name):
  saved={n:self.r[n] for n in [*range(2,18),28,29]};self.bits=[];self.edges=[]
  self.run(self.sym[name],-1)
  assert all(self.r[n]==v for n,v in saved.items()) and self.r[1]==0 and not self.calls and not self.stack,('ABI',name)
old=Device(B);new=Device(O);rng=random.Random(18017);pad_cases=0
pairs=[(0,0),(15,0),(0,15),(15,15),(0xffff,0xffff)]+[(1<<i,1<<(15-i)) for i in range(16)]+[(rng.randrange(65536),rng.randrange(65536)) for _ in range(2048)]
for pads in pairs:
 for c in (old,new):
  c.r[:]=[0]*32;c.mem[:]=bytes(65536);c.cycles=0;c.pad_mode=True;c.pads=pads;c.index=16
  c.mem[0x22]=0x90;c.run_fn('ReadControllers')
  assert c.get('joypad1_status_lo',2)==pads[0].to_bytes(2,'little') and c.get('joypad2_status_lo',2)==pads[1].to_bytes(2,'little')
  assert c.get('joypadsConnectionStatus')==b'\3' and c.mem[0x22]&0x90==0x90
  assert c.get('sfa_reset_requested')==bytes([int(15 in pads)])
 pad_cases+=1
# Full event/routing matrix and long expiry/retrigger sequences compare state
# and all 16 wire payload bits against the independent compiled C oracle.
haptic_cases=0
for c in (old,new):c.pad_mode=False;c.put(c.request,[0,0]);c.put(c.remaining,[1,1])
for mode in (0,1):
 for phase,seat in [(0,0),(1,0),(1,1),(6,1)]:
  for fighter in range(2):
   for sound in range(256):
    results=[]
    for c in (old,new):
     c.put('game_mode',[mode]);c.put('network',[phase,0,0,seat]);c.put(c.request,[0,0]);c.put(c.remaining,[1,1]);c.r[24]=fighter;c.r[22]=sound;c.run_fn('HapticEvent')
     c.run_fn('HapticTick');results.append((c.get(c.request,2),c.get(c.remaining,2),c.bits))
    assert results[0]==results[1],('Event',mode,phase,seat,fighter,sound,results)
    haptic_cases+=1
for tick in range(2048):
 op=rng.choice(('HapticEvent','HapticTick','HapticTick','HapticStop'));fighter=rng.randrange(2);sound=rng.randrange(12)
 result=[]
 for c in (old,new):
  c.put('game_mode',[1]);c.put('network',[0,0,0,0]);c.r[24]=fighter;c.r[22]=sound;c.run_fn(op)
  result.append((c.get(c.request,2),c.get(c.remaining,2),c.bits))
 assert result[0]==result[1],('Sequence',tick,op,result)
report=dict(passed=True,pad_cases=pad_cases,haptic_event_cases=haptic_cases,haptic_sequence_steps=2048,pad_bits_exact=True,reset_chord_exact=True,haptic_payloads_exact=True,abi_preserved=True)
(O/'kernel-assembly-checks.json').write_text(json.dumps(report,indent=2));print(json.dumps(report))
