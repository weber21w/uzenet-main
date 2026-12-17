#!/usr/bin/env python3
"""Capture Applesoft FAC arithmetic from the verified original Apple II ROM."""
import argparse,hashlib,json,random,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',type=Path,required=True);ap.add_argument('--cases',type=int,default=2048);args=ap.parse_args()
 sys.path.insert(0,str(args.py65_root));from py65.devices.mpu6502 import MPU
 import py65.devices.mpu6502 as cpu_source
 from analyze_reference_tas import apple_float
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();assert hashlib.sha1(rom).hexdigest()=='b8ea90abe135a0031065e01697c4a3a20d51198b'
 machine=MPU();machine.memory[0xc000:]=rom
 def call(address,a=0,x=0,y=0):
  machine.pc=address;machine.a=a;machine.x=x;machine.y=y;machine.sp=255;machine.stPushWord(0x1ff)
  for _ in range(20000):
   if machine.pc==0x200:return
   machine.step()
  raise RuntimeError(hex(machine.pc))
 def internal():
  m=int.from_bytes(bytes(machine.memory[0x9e:0xa2])+bytes([machine.memory[0xac]]),'big')
  e=machine.memory[0x9d];n=int(bool(machine.memory[0xa2]&128))
  return {'mantissa':m if e else 0,'exponent':e,'negative':n if e else 0}
 def store():
  call(0xeb2b,0,0x20,3);b=bytes(machine.memory[0x320:0x325]);return b.hex() if b[0] else '0000000000'
 gen=random.Random(1985);cases=[]
 def value():return bytes([gen.randrange(100,155),gen.randrange(256),gen.randrange(256),gen.randrange(256),gen.randrange(256)])
 for operation,address in [('Add',0xe7be),('Subtract',0xe7a7),('Multiply',0xe97f),('Divide',0xea66)]:
  for i in range(args.cases):
   a,b=value(),value();left,right=(a,b) if operation in ('Subtract','Divide') else (b,a)
   machine.memory[0x300:0x305]=right;machine.memory[0x310:0x315]=left
   call(0xeaf9,0,0,3);call(address,0x10,0,3);fac=internal()
   call(0xec23);floor=int(apple_float(bytes.fromhex(store())))
   # Repeat for STORE; INT intentionally mutates the FAC.
   call(0xeaf9,0,0,3);call(address,0x10,0,3)
   cases.append({'operation':operation,'left':a.hex(),'right':b.hex(),'fac':fac,'stored':store(),'floor':floor})
  print(operation,args.cases,'original ROM cases',flush=True)
 # Exercise E9B0/E8DA's carry-sensitive consecutive-zero shortcut, including
 # retained guard bytes. These are FAC primitives: left is the initial FAC,
 # whereas BASIC binary expressions place their right operand in FAC.
 structured=0
 for mask in range(16):
  for byte in (1,0x37,0x7f,0x95,0xff):
   for guard in (0,1,0x7f,0x80,0xff):
    for b in (bytes.fromhex('899e26d662'),bytes.fromhex('7e4ccccccd')):
     a=bytes([128])+bytes((byte if mask&(1<<i) else 0)&(127 if i==0 else 255) for i in range(4))
     machine.memory[0x300:0x305]=a;machine.memory[0x310:0x315]=b
     def multiply():
      call(0xeaf9,0,0,3);machine.memory[0xac]=guard;call(0xe97f,0x10,0,3)
     multiply();fac=internal();call(0xec23);floor=int(apple_float(bytes.fromhex(store())))
     multiply();cases.append({'operation':'Multiply','left':a.hex(),'right':b.hex(),'guard':guard,'fac':fac,'stored':store(),'floor':floor});structured+=1
 chains=[]
 for i in range(512):
  a=value();machine.memory[0x300:0x305]=a;call(0xeaf9,0,0,3);steps=[]
  for step in range(8):
   # Keep values bounded while retaining extension bits between operators.
   operand=bytes([gen.randrange(126,130),gen.randrange(256),gen.randrange(256),gen.randrange(256),gen.randrange(256)])
   operation,address=gen.choice([('Add',0xe7be),('Multiply',0xe97f)])
   machine.memory[0x310:0x315]=operand;call(address,0x10,0,3)
   steps.append({'operation':operation,'operand':operand.hex(),'fac':internal()})
  chains.append({'initial':a.hex(),'steps':steps,'stored':store()})
 result={'rom_sha256':hashlib.sha256(rom).hexdigest(),'cpu_source_sha256':hashlib.sha256(Path(cpu_source.__file__).read_bytes()).hexdigest(),
  'source':'Original EAF9/EB2B/E7BE/E7A7/E97F/EA66/EC23 routines, unmodified ROM',
  'cases':cases,'chains':chains,'structured_zero_byte_multiplications':structured,'scope':'FAC primitives, zero-byte multiply carry shortcut and integer conversion; no overflow/divide-by-zero cases'}
 (ROOT/'tests/fixtures/float_original.json').write_text(json.dumps(result,separators=(',',':'))+'\n')
 print(len(cases),'binary operations and',len(chains),'extended-FAC chains captured')
if __name__=='__main__':main()
