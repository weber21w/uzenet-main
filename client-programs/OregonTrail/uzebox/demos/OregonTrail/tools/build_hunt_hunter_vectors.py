#!/usr/bin/env python3
"""Execute unmodified LC input/walking code over continuous control sequences."""
import argparse,hashlib,json,random,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
FIELDS=('x','y','aim','turns','turn','walking','period','poll_count','move_count','phase','escape','paused')
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',required=True,type=Path);args=ap.parse_args();sys.path.insert(0,str(args.py65_root))
 from py65.devices.mpu6502 import MPU
 raw=(ROOT/'reference/recovered/hunt_lc_d000_ffff.bin').read_bytes();fields=json.loads((ROOT/'tests/fixtures/hunt_field_original.json').read_text())['cases'];r=random.Random(0xEB7C);cases=[]
 keys=[0]*8+[13,8,11,21,10]+list(b';POIK,./poik')
 for index in range(80):
  f=fields[index%len(fields)];m=MPU();m.memory[0xd000:]=raw;m.memory[0xe6]=0x40
  x,y=f['hunter'];aim=f['aim']
  if index>=40:x=r.choice([0,1,2,257,258,259]);y=r.choice([0,1,2,162,163,164]);aim=index%8
  def word(a,v):m.memory[a]=v&255;m.memory[a+1]=(v>>8)&255
  for a,v in zip([0xedfd,0xedff,0xee01,0xee03],[x,y,x+20,y+27]):word(a,v)
  m.memory[0xee05:0xee0d]=[aim,0,0,0,1 if index<40 else 8,3,8,0];m.memory[0xedf8]=0
  m.memory[0xedf9]=len(f['scenery_boxes']);m.memory[0xedfa]=0;m.memory[0xedf7]=0;m.memory[0xee0d:0xee0f]=[128,128]
  for i,box in enumerate(f['scenery_boxes']):
   m.memory[0xee6e+i]=box[0]&255;m.memory[0xee76+i]=box[0]>>8;m.memory[0xee7e+i]=box[1]
   m.memory[0xee86+i]=box[2]&255;m.memory[0xee8e+i]=box[2]>>8;m.memory[0xee96+i]=box[3]
  def state():
   b=m.memory
   return [b[0xedfd]+256*b[0xedfe],b[0xedff],b[0xee05],b[0xee06],b[0xee07] if b[0xee07]<128 else b[0xee07]-256,int(bool(b[0xee08]&128)),b[0xee09],b[0xee0a],b[0xee0b],b[0xee0c],b[0xedf8],0]
  case={'field':index%len(fields),'before':state(),'ticks':[]}
  for tick in range(256):
   key=(13 if tick==2 else r.choice(keys) if tick%3==2 else 0)
   m.memory[0xc000]=128|key if key else 0;m.pc=0xe0b3;count=0
   while m.pc!=0xe0c9:
    m.step();count+=1;assert count<100000,(index,tick,hex(m.pc))
   case['ticks'].append([key,state()])
  cases.append(case)
 out={'source_sha256':hashlib.sha256(raw).hexdigest(),'state_fields':FIELDS,'cases':cases,'scope':'Unmodified E0B3-E0C8/EB5C-ED1D; 80 continuous256-tick keyboard sequences, all5regional fields and screen bounds; source entry states, not a TAS capture'}
 (ROOT/'tests/fixtures/hunt_hunter_original.json').write_text(json.dumps(out,separators=(',',':'))+'\n');print('Original hunter controls:',len(cases)*256,'ticks')
if __name__=='__main__':main()
