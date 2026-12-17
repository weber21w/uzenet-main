#!/usr/bin/env python3
"""Execute the original E56C initializer to capture regional scenery oracles."""
import argparse,hashlib,json,random,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',required=True,type=Path);args=ap.parse_args();sys.path.insert(0,str(args.py65_root))
 from py65.devices.mpu6502 import MPU
 raw=(ROOT/'reference/recovered/hunt_lc_d000_ffff.bin').read_bytes();r=random.Random(0xE2A7);cases=[]
 for index in range(40):
  region=index%5;basic=bytes(r.randrange(256) for _ in range(5));timer=r.randrange(65536)
  if index==0:basic=bytes.fromhex('80542c3fc9');timer=191
  m=MPU();m.memory[0xd000:]=raw;m.memory[0xe6]=0x40
  m.memory[0x8ae9:0x8af0]=[0,0,0,0,1,1,region];m.memory[0xc9:0xce]=basic
  m.memory[0x4e]=timer&255;m.memory[0x4f]=timer>>8
  m.a=0xe9;m.y=0x8a;m.pc=0xe56c;m.sp=255;m.stPush(1);m.stPush(255);steps=0
  while m.pc!=0x200:
   m.step();steps+=1;assert steps<2000000,hex(m.pc)
  boxes=[]
  for i in range(m.memory[0xedf9]):boxes.append([m.memory[0xee6e+i]+256*m.memory[0xee76+i],m.memory[0xee7e+i],m.memory[0xee86+i]+256*m.memory[0xee8e+i],m.memory[0xee96+i]])
  image=b''.join(bytes(m.memory[0x4000+(y&7)*1024+((y>>3)&7)*128+(y>>6)*40:0x4000+(y&7)*1024+((y>>3)&7)*128+(y>>6)*40+40]) for y in range(192))
  cases.append({'basic':basic.hex(),'timer':timer,'region':region,'aim':m.memory[0xee05],
   'hunter':[m.memory[0xedfd]+256*m.memory[0xedfe],m.memory[0xedff]],'scenery_boxes':boxes,
   'retry':list(m.memory[0xee2d:0xee2f]),'rng':bytes(m.memory[0xf5cf:0xf5d5]).hex(),'initial_hgr_sha256':hashlib.sha256(image).hexdigest()})
  if index==0:(ROOT/'tests/fixtures/hunt_initial_original.hgr').write_bytes(image)
 report={'source_sha256':hashlib.sha256(raw).hexdigest(),'cases':cases,'scope':'Unmodified recovered LC E56C, original seed and HGR initialization, all five terrain regions'}
 (ROOT/'tests/fixtures/hunt_field_original.json').write_text(json.dumps(report,indent=2)+'\n');print('Original field initializers:',len(cases),'across all five regions')
if __name__=='__main__':main()
