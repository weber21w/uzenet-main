#!/usr/bin/env python3
"""Compose ROM river arithmetic/loss draws with separately verified daily rest."""
import argparse,ctypes as C,hashlib,json,random,subprocess,sys,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',required=True,type=Path);args=ap.parse_args();sys.path.insert(0,str(args.py65_root))
 from py65.devices.mpu6502 import MPU
 from applesoft_float import encode,decode
 from party_wire import Party,sample_party
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();m=MPU();m.memory[0xc000:]=rom
 def call(pc,a=0,x=0,y=0):
  m.pc=pc;m.a=a;m.x=x;m.y=y;m.sp=255;m.stPushWord(0x1ff)
  for _ in range(20000):
   if m.pc==0x200:return
   m.step()
  raise AssertionError(hex(m.pc))
 def store():call(0xeb2b,0,0x20,3);return bytes(m.memory[0x320:0x325])
 def op(a,b,address,integer=False):
  m.memory[0x300:0x305]=b;m.memory[0x310:0x315]=a;call(0xeaf9,0,0,3);call(address,0x10,0,3)
  if integer:call(0xec23);return int(decode(store()))
  return store()
 def draw():
  m.memory[0x300:0x305]=encode(1);call(0xeaf9,0,0,3);call(0xefae);return bytes(m.memory[0xc9:0xce])
 def roll(prob):return decode(draw())<decode(prob)
 def div(a,b):return op(a,b,0xea66)
 def add(a,b):return op(a,b,0xe7be)
 def sub(a,b):return op(a,b,0xe7a7)
 def mul(a,b):return op(a,b,0xe97f)
 def amount(scale):return op(mul(draw(),encode(scale)),encode(1),0xe7be,True)
 gen=random.Random(50150);seeds=json.loads((ROOT/'tests/fixtures/random_original.json').read_text())['positive_oracle_cases'];cases=[]
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'rest.so';subprocess.run(['cc','-shared','-fPIC',*[str(ROOT/n) for n in ('daily_sim.c','oregon_float.c','oregon_random.c','journey_events.c','grave_game.c')],'-o',str(so)],check=True)
  lib=C.CDLL(str(so));ptr=C.POINTER(Party);lib.OregonDailyRefreshFactors.argtypes=[ptr,C.c_uint8];lib.OregonDailyMirror.argtypes=[ptr];lib.OregonDailyRiverAdvance.argtypes=[ptr,C.c_uint8]
  for index in range(1536):
   method=index%3+1;r=(index//3)%4
   if method==3:r=0 if index&1 else 2
   water=[0,.2,.25,.7,.75,.9,1,1.234567,2,4,.05,8][(index//12)%12];water=encode(water)
   if index>=1152:method=3;r=0;water=encode(8)
   p=sample_party();p.landmark=[1,2,9,12][r];p.next_landmark=p.landmark+1;p.month=7;p.day=1;p.leg_month=7;p.alive=(1<<gen.randrange(1,6))-1
   p.condition[:]=[0]*5;p.duration[:]=[0]*5;p.items[:]=[gen.randrange(6),gen.randrange(12),gen.randrange(201),gen.randrange(4),gen.randrange(4),gen.randrange(4),gen.randrange(300,2001)]
   if index>=1152:p.alive=1;p.items[:]=[0]*7
   p.health=gen.randrange(100);p.health_frac=0;p.weather=p.temperature=gen.randrange(6);p.precip=0;p.weather_ready=1
   p.simulation_flags=1 if index>=1152 else index&1;p.random_ready=1;p.random_state[:]=bytes.fromhex(seeds[index+512][0]);p.money=50 if index%31==0 else 100 if index%29==0 else 9415
   lib.OregonDailyRefreshFactors(C.byref(p),0);p.simulation[1][:]=water;lib.OregonDailyMirror(C.byref(p));before=bytes(p)
   depth=op(mul(add(encode([1,1,20,6][r]),mul(water,encode(2))),encode(10)),encode(.5),0xe7be,True)
   width=op(encode([600,220,400,1000][r]),mul(encode(15),water),0xe7be,True);rs=add(encode([3,2,5,7][r]),water)
   speed_q8=op(rs,encode(256),0xe97f,True);bottom=[0,1,2,2][r];optional=[2,0,2,1][r]
   override=method==1 and index%11==0
   if override:depth=24;bottom=2
   guide=5 if index&1 and r!=1 else 1;days=2+index%5;loss=[0]*7;drowned=0;message=0;returned=1
   m.memory[0xc9:0xce]=bytes(p.random_state)
   def rest(n):
    p.random_state[:]=bytes(m.memory[0xc9:0xce]);lib.OregonDailyRiverAdvance(C.byref(p),n);m.memory[0xc9:0xce]=bytes(p.random_state)
   def supplies(prob):
    for item in range(1,7):
     chosen=roll(prob)
     if p.items[item] and chosen:
      lost=amount(p.items[item]);p.items[item]-=lost;loss[item]+=lost
   def oxen(prob):
    half=bool(p.simulation_flags&1);whole=p.items[0];n=whole if whole else int(half);lost=sum(roll(prob) for _ in range(n));loss[0]+=lost
    if lost>whole:p.items[0]=0;p.simulation_flags&=~1
    else:p.items[0]-=lost
   def people(prob):
    nonlocal drowned
    count=p.alive.bit_count()
    for i in range(1 if count>1 else 0,count):
     if roll(prob):drowned|=1<<i;p.condition[i]=-2
   def has_loss():return bool(any(loss) or drowned)
   def ratio(n,d):return div(encode(n),encode(d))
   def guided(value,denominator):return div(div(value,encode(denominator)),encode(guide))
   if method==1:
    if depth<25:
     if bottom==1:
      message=1
      if roll(div(encode(.4),encode(guide))):message=2;rest(1)
     elif bottom==2:
      message=3
      if roll(div(encode(.16),encode(guide))):
       supplies(add(encode(.1),mul(draw(),encode(.3))));message=4 if has_loss() else 5
    elif depth<30:message=6;rest(1)
    else:
     rd=ratio(depth,10);supplies(guided(rd,10));oxen(guided(sub(rd,encode(1)),10));people(guided(sub(rd,encode(2.5)),10))
     if has_loss():message=7
   elif method==2:
    message=8
    if depth<15:returned=0
    else:
     rest(1);message=9;prob=div(mul(encode(depth>25),div(rs,encode(20))),encode(guide))
     if roll(prob):
      supplies(div(add(encode(.4),div(rs,encode(25))),encode(guide)));people(guided(sub(rs,encode(3)),15))
      if has_loss():message=10
   else:
    message=11
    if depth<25 or p.money<100:returned=0
    else:
     p.money-=100;rest(days);message=12
     prob=add(mul(encode(.05),encode(decode(rs)>5)),mul(encode(.1),encode(decode(rs)>10)))
     if roll(prob):
      supplies(encode(.8));people(encode(.2));oxen(encode(.5));message=13 if has_loss() else 14
   p.random_state[:]=bytes(m.memory[0xc9:0xce])
   cases.append({'before':before.hex(),'method':method,'argument':days if method==3 else guide,'geometry':{'depth_tenths':depth,'width':width,'speed_q8':speed_q8,'bottom':bottom,'optional':optional,'speed':rs.hex()},'synthetic_shallow_rough_geometry':override,'returned':returned,'message':message,'loss':loss,'drowned_mask':drowned,'after':bytes(p).hex()})
 report={'rom_sha256':hashlib.sha256(rom).hexdigest(),'cases':cases,'scope':'Unmodified ROM RND/FAC/INT for RIVER geometry/probability/loss expressions; daily rest composed from production daily engine independently checked against99 original days and480 ROM weather entries; synthetic input states, not complete original branch captures'}
 (ROOT/'tests/fixtures/river_math_original.json').write_text(json.dumps(report,separators=(',',':'))+'\n');print('Original-ROM river expressions:',len(cases),'composed crossing cases')
if __name__=='__main__':main()
