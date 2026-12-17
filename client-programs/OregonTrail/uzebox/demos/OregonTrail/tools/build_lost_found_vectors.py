#!/usr/bin/env python3
"""Original-ROM LF.LIB draws, quantities and source inventory branches."""
import argparse,hashlib,json,random,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',required=True,type=Path);args=ap.parse_args();sys.path.insert(0,str(args.py65_root))
 from py65.devices.mpu6502 import MPU
 from applesoft_float import encode,decode
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();assert hashlib.sha256(rom).hexdigest()=='aab38a03ca8deabbb2f868733148c2efd6f655a59cd9c5d058ef3e0b7aa86a1a'
 m=MPU();m.memory[0xc000:]=rom
 def call(pc,a=0,x=0,y=0):
  m.pc=pc;m.a=a;m.x=x;m.y=y;m.sp=255;m.stPushWord(0x1ff)
  for _ in range(20000):
   if m.pc==0x200:return
   m.step()
  raise AssertionError(hex(m.pc))
 def store():call(0xeb2b,0,0x20,3);return bytes(m.memory[0x320:0x325])
 def load(b):m.memory[0x300:0x305]=b;call(0xeaf9,0,0,3)
 def draw():load(encode(1));call(0xefae);return bytes(m.memory[0xc9:0xce])
 def amount(scale):
  sample=draw();load(encode(scale));m.memory[0x310:0x315]=sample;call(0xe97f,0x10,0,3)
  load(store());m.memory[0x310:0x315]=encode(1);call(0xe7be,0x10,0,3);call(0xec23);return int(decode(store()))
 gen=random.Random(52010);seeds=json.loads((ROOT/'tests/fixtures/random_original.json').read_text())['positive_oracle_cases'];cases=[]
 for i in range(1536):
  kind=[21,24,25][i%3];items=[gen.choice([0,1,2,3,99,100,101,200]),gen.randrange(13),gen.randrange(201),gen.randrange(4),gen.randrange(4),gen.randrange(4),gen.randrange(2001)];half=i&1
  seed=seeds[i][0];m.memory[0xc9:0xce]=bytes.fromhex(seed);after=items[:];loss=[0]*7
  if kind==25:
   load(encode(4));m.memory[0x310:0x315]=draw();load(encode(4));call(0xe97f,0x10,0,3);call(0xec23);item=int(decode(store()));item=6 if item==3 else item
   yy=items[item]+(.5 if item==0 and half else 0)
   if yy:
    # Preserve the original overlapping comparisons for100<YY<101.
    scale=100*(yy>100)+yy*(yy<101);loss[item]=amount(scale)
    after[item]=max(0,items[item]-loss[item])
    if item==0 and loss[item]>items[item]:half=0
  else:
   for item in range(1,7 if kind==21 else 6):
    chosen=decode(draw())<.5
    if kind==24 and chosen:
     n=amount(3)*(21 if item==2 else 1)
     if item<3 or items[item]+n<4:loss[item]=n;after[item]+=n
    elif kind==21 and chosen and items[item]:loss[item]=amount(items[item]);after[item]-=loss[item]
  cases.append({'kind':kind,'items':items,'half':i&1,'seed':seed,'after':after,'after_half':half,'loss':loss,'rng_after':bytes(m.memory[0xc9:0xce]).hex()})
 report={'rom_sha256':hashlib.sha256(rom).hexdigest(),'cases':cases,'scope':'LF.LIB50000/51000/52000 source branches with unmodified original ROM RND/FAC/INT; synthetic inventories including lone half ox and100.5 overlap. Not additional complete original input runs.'}
 (ROOT/'tests/fixtures/lost_found_original.json').write_text(json.dumps(report,separators=(',',':'))+'\n');print('Original LF expressions:',len(cases))
if __name__=='__main__':main()
