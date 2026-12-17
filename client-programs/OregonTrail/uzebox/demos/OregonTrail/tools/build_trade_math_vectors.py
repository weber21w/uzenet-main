#!/usr/bin/env python3
"""Evaluate TRADE.LIB expressions with original Applesoft ROM primitives."""
import argparse,hashlib,json,random,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',required=True,type=Path);args=ap.parse_args();sys.path.insert(0,str(args.py65_root))
 from py65.devices.mpu6502 import MPU
 from applesoft_float import encode,decode
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();m=MPU();m.memory[0xc000:]=rom
 assert hashlib.sha256(rom).hexdigest()=='aab38a03ca8deabbb2f868733148c2efd6f655a59cd9c5d058ef3e0b7aa86a1a'
 def call(pc,a=0,x=0,y=0):
  m.pc=pc;m.a=a;m.x=x;m.y=y;m.sp=255;m.stPushWord(0x1ff)
  for _ in range(20000):
   if m.pc==0x200:return
   m.step()
  raise AssertionError(hex(m.pc))
 def store():call(0xeb2b,0,0x20,3);return bytes(m.memory[0x320:0x325])
 def floor():call(0xec23);return int(decode(store()))
 def operation(a,b,address,rounded=True):
  m.memory[0x300:0x305]=b;m.memory[0x310:0x315]=a
  call(0xeaf9,0,0,3);call(address,0x10,0,3)
  return store() if rounded else floor()
 def draw():
  m.memory[0x300:0x305]=encode(1);call(0xeaf9,0,0,3);call(0xefae)
  return bytes(m.memory[0xc9:0xce])
 def ranged(n):return operation(encode(n),draw(),0xe97f,False)
 random_cases=json.loads((ROOT/'tests/fixtures/random_original.json').read_text())['positive_oracle_cases'];r=random.Random(0x50011);cases=[]
 for index,(seed,_) in enumerate(random_cases[:1024]):
  m.memory[0xc9:0xce]=bytes.fromhex(seed)
  items=[r.randrange(21),r.randrange(50),r.randrange(501),r.randrange(4),r.randrange(4),r.randrange(4),r.randrange(2001)];half=index&1
  x=ranged(7);y=ranged(7)
  if y==x:y=(y+1)%7
  price=[encode(n) for n in (20,10,.1,10,10,10,.2)]
  z=operation(encode(1.2),draw(),0xe97f);z=operation(encode(1),z,0xe7be)
  z=operation(price[y],z,0xe97f);z=operation(price[x],z,0xea66)
  give=1;receive=int(decode(z))
  if decode(z)<1:give=operation(encode(1),z,0xea66,False);receive=1
  if {x,y}=={2,6}:give*=50;receive*=50
  offer={'give_count':give,'receive_count':receive,'give_item':x,'receive_item':y,'status':0,'female':0}
  available=decode(draw())
  total=items[y]+receive+(half*.5 if y==0 else 0)
  fits=total<=(3 if 3<=y<=5 else 2000 if y==6 else 20 if y==0 else 65535)
  if available<=decode(encode(.95)) and fits:
   offer['status']=1
   if items[x]+(half if x==0 else 0)>=give:
    offer['status']=2;offer['female']=int(decode(draw())>decode(encode(.67)))
  cases.append({'seed':seed,'items':items,'half':half,'offer':offer,'rng_after':bytes(m.memory[0xc9:0xce]).hex()})
 report={'rom_sha256':hashlib.sha256(rom).hexdigest(),'cases':cases,'scope':'TRADE.LIB expression ordering using unmodified ROM RND, FAC arithmetic and INT; synthetic inventory/seed entries, not additional complete TAS executions'}
 (ROOT/'tests/fixtures/trade_math_original.json').write_text(json.dumps(report,separators=(',',':'))+'\n');print('Original trade arithmetic:',len(cases),'complete offers')
if __name__=='__main__':main()
