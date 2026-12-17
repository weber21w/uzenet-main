#!/usr/bin/env python3
"""Generate hunting RNG oracles by executing the recovered original LC code."""
import argparse,hashlib,json,random,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',required=True,type=Path);args=ap.parse_args()
 sys.path.insert(0,str(args.py65_root));from py65.devices.mpu6502 import MPU
 raw=(ROOT/'reference/recovered/hunt_lc_d000_ffff.bin').read_bytes();m=MPU();m.memory[0xd000:]=raw
 def call(pc):
  m.sp=255;m.stPush(1);m.stPush(255);m.pc=pc
  steps=0
  while m.pc!=0x200:
   m.step();steps+=1
   assert steps<3000
 r=random.Random(0xE003);seeds=[];cases=[]
 for index in range(64):
  basic=bytes(r.randrange(256) for _ in range(5));timer=r.randrange(65536)
  m.memory[0xc9:0xce]=basic;m.memory[0x4e]=timer&255;m.memory[0x4f]=timer>>8
  # E5BB..E5CE prepares the FAC; stop after its original F552 seed call.
  m.pc=0xe5bb
  while m.pc!=0xe5d1:m.step()
  state=bytes(m.memory[0xf5cf:0xf5d5]);seeds.append({'basic':basic.hex(),'timer':timer,'state':state.hex()})
  for step in range(64):
   limit=[0,1,2,3,4,5,7,8,9,41,100,1000,1700,65535][step%14] if step<28 else r.randrange(65536)
   before=bytes(m.memory[0xf5cf:0xf5d5]);m.a=limit&255;m.x=limit>>8
   call(0xf50a)
   cases.append({'before':before.hex(),'limit':limit,'after':bytes(m.memory[0xf5cf:0xf5d5]).hex(),'result':m.a+256*m.x,'carry':m.p&1})
 out={'source_sha256':hashlib.sha256(raw).hexdigest(),'seeds':seeds,'cases':cases,
  'scope':'Recovered original 6502 seed/range routines executed unmodified; no complete hunting gameplay equivalence claim'}
 (ROOT/'tests/fixtures/hunt_random_original.json').write_text(json.dumps(out,indent=2)+'\n');print('Original hunt RNG:',len(seeds),'seed oracles,',len(cases),'range calls')
if __name__=='__main__':main()
