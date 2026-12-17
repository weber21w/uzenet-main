#!/usr/bin/env python3
"""Run original FOUT then FIN for stored positive TOMB distance values."""
import argparse,hashlib,json,random,sys,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',required=True,type=Path);args=ap.parse_args();sys.path.insert(0,str(args.py65_root))
 from py65.devices.mpu6502 import MPU
 from applesoft_float import encode
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();m=MPU();m.memory[0xc000:]=rom
 with zipfile.ZipFile(ROOT/'tests/build/tas-replay/full/snapshots.zip') as z:m.memory[:512]=z.read('ram/03840.bin')[:512]
 def call(pc,a=0,x=0,y=0):
  m.pc=pc;m.a=a;m.x=x;m.y=y;m.sp=255;m.stPushWord(0x1ff)
  for _ in range(100000):
   if m.pc==0x200:return
   m.step()
  raise AssertionError(hex(m.pc))
 gen=random.Random(0xed34);values=[encode(n) for n in [0,69.125,.1,100.12345678,20.12345678,1/3,250,1e-30,1e-9]]
 values+=[bytes([gen.randrange(1,137),gen.randrange(128),gen.randrange(256),gen.randrange(256),gen.randrange(256)]) for _ in range(2048)]
 cases=[]
 for value in values:
  m.memory[0x300:0x305]=value;call(0xeaf9,0,0,3);call(0xed34)
  text=bytes(m.memory[0x100:0x140]).split(b'\0')[0]
  m.memory[0x300:0x301+len(text)]=text+b'\0';m.memory[0xb8:0xba]=[255,2]
  call(0xb1);call(0xec4a,m.a);call(0xeb2b,0,0x20,3);after=bytes(m.memory[0x320:0x325])
  cases.append({'before':value.hex(),'text':text.decode(),'after':after.hex() if after[0] else '0000000000'})
 report={'rom_sha256':hashlib.sha256(rom).hexdigest(),'cases':cases,'scope':'Unmodified original ED34 FOUT, actual ZP CHRGET and EC4A FIN; positive stored floats through255 including tiny exponents'}
 (ROOT/'tests/fixtures/number_text_original.json').write_text(json.dumps(report,separators=(',',':'))+'\n');print('Original numeric text roundtrip:',len(cases),'cases')
if __name__=='__main__':main()
