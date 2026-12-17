#!/usr/bin/env python3
"""Original FIN('.8') + stored FS boundary results, without guest math patches."""
import argparse,gzip,hashlib,json,random,sys,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',type=Path,required=True);args=ap.parse_args();sys.path.insert(0,str(args.py65_root));from py65.devices.mpu6502 import MPU
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();assert hashlib.sha256(rom).hexdigest()=='aab38a03ca8deabbb2f868733148c2efd6f655a59cd9c5d058ef3e0b7aa86a1a';m=MPU();m.memory[0xc000:]=rom
 with zipfile.ZipFile(ROOT/'tests/build/tas-replay/full/snapshots.zip')as z:m.memory[:512]=z.read('ram/03840.bin')[:512]
 def call(pc,a=0,x=0,y=0):
  m.pc=pc;m.a=a;m.x=x;m.y=y;m.sp=255;m.stPushWord(0x1ff)
  for _ in range(100000):
   if m.pc==0x200:return
   m.step()
  raise AssertionError(hex(m.pc))
 gen=random.Random(0x322587);inputs=[bytes(5),bytes.fromhex('654ccccccd')]
 for exponent in range(1,137):
  for mantissa in (0,0x4ccccccc,0x4ccccccd,0x7fffffff):inputs.append(bytes([exponent])+mantissa.to_bytes(4,'big'))
 inputs.extend(bytes([gen.randrange(1,137),gen.randrange(128),gen.randrange(256),gen.randrange(256),gen.randrange(256)])for _ in range(512));cases=[]
 for value in inputs:
  m.memory[0x300:0x303]=b'.8\0';m.memory[0xb8:0xba]=[255,2];call(0xb1);call(0xec4a,m.a)
  assert bytes(m.memory[0x9d:0xa2])==bytes.fromhex('80cccccccc')and m.memory[0xac]==128
  m.memory[0x310:0x315]=value;call(0xe7be,0x10,0,3);call(0xeb2b,0,0x20,3);cases.append(dict(before=value.hex(),after=bytes(m.memory[0x320:0x325]).hex()))
 f=dict(rom_sha256=hashlib.sha256(rom).hexdigest(),literal_fac=dict(exponent=128,mantissa='cccccccc',extension=128),cases=cases,scope='Unmodified original CHRGET/FIN(.8)/E7BE/EB2B. Labeled stored nonnegative fatigue boundaries, including actual winter day232; these are isolated arithmetic cases, not complete games.')
 p=ROOT/'tests/fixtures/fatigue_literal_original.json.gz';p.write_bytes(gzip.compress(json.dumps(f,separators=(',',':')).encode(),mtime=0));print('Original literal-fatigue cases',len(cases))
if __name__=='__main__':main()
