#!/usr/bin/env python3
"""Original-ROM INT quantity expressions, including the FAC multiplication quirk."""
import argparse,ctypes as C,hashlib,json,random,subprocess,sys,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',required=True,type=Path);args=ap.parse_args();sys.path.insert(0,str(args.py65_root))
 from py65.devices.mpu6502 import MPU
 from applesoft_float import encode,decode
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();m=MPU();m.memory[0xc000:]=rom
 def call(pc,a=0,x=0,y=0):
  m.pc=pc;m.a=a;m.x=x;m.y=y;m.sp=255;m.stPushWord(0x1ff)
  for _ in range(20000):
   if m.pc==0x200:return
   m.step()
  raise AssertionError(hex(m.pc))
 def store():call(0xeb2b,0,0x20,3);return bytes(m.memory[0x320:0x325])
 def load(b):m.memory[0x300:0x305]=b;call(0xeaf9,0,0,3)
 seeds=json.loads((ROOT/'tests/fixtures/random_original.json').read_text())['positive_oracle_cases'];cases=[]
 # Candidate search uses C only to find rare samples; every candidate's
 # transition and quantity below is executed again in the original ROM.
 special=[]
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'rng.so';subprocess.run(['cc','-O2','-shared','-fPIC',str(ROOT/'oregon_random.c'),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));T=C.c_uint8*5;lib.OregonRandomNext.argtypes=[T];gen=random.Random(0x50205)
  for _ in range(2000000):
   state=T(128,gen.randrange(128),gen.randrange(256),gen.randrange(256),gen.randrange(256));before=bytes(state).hex();lib.OregonRandomNext(state)
   if state[2]==0 and state[3]==0 and state[4]:special.append(before)
   if len(special)==16:break
 assert len(special)==16
 selected=[s[0] for s in seeds[:2048]]+special*15
 for i,seed in enumerate(selected):
  scale=[0,1,2,3,7,10,41,100,120,255,256,257,2000,32767,65535][i%15]
  for mode in range(4):
   m.memory[0xc9:0xce]=bytes.fromhex(seed);load(encode(1));call(0xefae);sample=bytes(m.memory[0xc9:0xce])
   half=mode==3 and i&1;limit=encode(scale+half*.5)
   load(sample if mode<2 else limit);m.memory[0x310:0x315]=limit if mode<2 else sample;call(0xe97f,0x10,0,3)
   if mode:
    load(store());m.memory[0x310:0x315]=encode(1);call(0xe7be,0x10,0,3)
   call(0xec23);result=int(decode(store()))
   cases.append({'seed':seed,'scale':scale,'mode':mode,'half':int(half),'result':result,'after':sample.hex()})
 report={'rare_consecutive_zero_samples':len(special),'rom_sha256':hashlib.sha256(rom).hexdigest(),'cases':cases,'scope':'Unmodified original RND/E97F multiplication/operator-stack rounding/INT. Modes: scale*RND; scale*RND+1; RND*scale+1; RND*(scale+half)+1. Synthetic boundaries, not additional full runs.'}
 (ROOT/'tests/fixtures/quantity_original.json').write_text(json.dumps(report,separators=(',',':'))+'\n');print('Original quantity cases:',len(cases))
if __name__=='__main__':main()
