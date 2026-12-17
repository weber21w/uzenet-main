#!/usr/bin/env python3
"""Run original E7A0 movement/collision cases with recorded original fields."""
import argparse,hashlib,json,random,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',required=True,type=Path);args=ap.parse_args();sys.path.insert(0,str(args.py65_root))
 from py65.devices.mpu6502 import MPU
 raw=(ROOT/'reference/recovered/hunt_lc_d000_ffff.bin').read_bytes();fields=json.loads((ROOT/'tests/fixtures/hunt_field_original.json').read_text())['cases'];r=random.Random(0xE818)
 sizes=[(28,20),(28,14),(28,17),(28,18),(21,10),(21,8)];cases=[]
 for index in range(256):
  field=index%len(fields);f=fields[field];species=index%6;w,h=sizes[species]
  x=r.randrange(-w,281);y=r.randrange(-h+1,192);dx=r.choice([-4,0,4]);dy=r.choice([-7,-2,-1,0,1,2,7]);frame=r.randrange(3);period=r.randrange(3,16)
  state=bytes(r.randrange(256) for _ in range(6));m=MPU();m.memory[0xd000:]=raw;m.memory[0xe6]=0x40
  def word(address,value):m.memory[address]=value&255;m.memory[address+2]=(value>>8)&255
  m.memory[0xedf9]=len(f['scenery_boxes']);m.memory[0xedfa]=0;m.memory[0xedf7]=0;m.memory[0xee0d]=species;m.memory[0xee0e]=128
  for i,box in enumerate(f['scenery_boxes']):
   m.memory[0xee6e+i]=box[0]&255;m.memory[0xee76+i]=box[0]>>8;m.memory[0xee7e+i]=box[1]
   m.memory[0xee86+i]=box[2]&255;m.memory[0xee8e+i]=box[2]>>8;m.memory[0xee96+i]=box[3]
  for a,v in zip([0xedfd,0xedff,0xee01,0xee03],[f['hunter'][0],f['hunter'][1],f['hunter'][0]+20,f['hunter'][1]+27]):m.memory[a]=v&255;m.memory[a+1]=v>>8
  for a,v in zip([0xee0f,0xee13,0xee17,0xee1b,0xee1f,0xee23],[x,y,x+w-1,y+h-1,dx,dy]):word(a,v)
  m.memory[0xee27]=period;m.memory[0xee29]=frame;m.memory[0xee2b]=128 if dx<0 else 0;m.memory[0xee2d]=0
  m.memory[0xf5cf:0xf5d5]=state;m.memory[0xf5db]=1;m.x=0;m.pc=0xe7a0;m.sp=255;m.stPush(1);m.stPush(255);steps=0
  while m.pc!=0x200:
   m.step();steps+=1;assert steps<200000,hex(m.pc)
  def get(address):return int.from_bytes(bytes((m.memory[address],m.memory[address+2])),'little',signed=True)
  cases.append({'field':field,'before':{'species':species,'x':x,'y':y,'dx':dx,'dy':dy,'frame':frame,'move_period':period,'flip':int(dx<0),'active':1,'move_countdown':1,'retry_countdown':0},
   'rng_before':state.hex(),'rng_after':bytes(m.memory[0xf5cf:0xf5d5]).hex(),
   'after':{'active':int(m.memory[0xee0d]<128),'x':get(0xee0f),'y':get(0xee13),'dx':get(0xee1f),'dy':get(0xee23),'frame':m.memory[0xee29],'move_period':m.memory[0xee27],'flip':m.memory[0xee2b]>>7,'move_countdown':m.memory[0xee2d]}})
 out={'source_sha256':hashlib.sha256(raw).hexdigest(),'cases':cases,'scope':'Unmodified original E7A0 routine, 256 synthetic entry states over 40 original regional fields; source boundary checks, not TAS gameplay captures'}
 (ROOT/'tests/fixtures/hunt_collision_original.json').write_text(json.dumps(out,indent=2)+'\n');print('Original collision routines:',len(cases),'cases')
if __name__=='__main__':main()
