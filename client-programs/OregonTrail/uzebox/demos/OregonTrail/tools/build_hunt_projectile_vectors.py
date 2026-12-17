#!/usr/bin/env python3
"""Execute original E6F3/E9BA projectile cases without changing its code."""
import argparse,hashlib,json,random,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',required=True,type=Path);args=ap.parse_args();sys.path.insert(0,str(args.py65_root))
 from py65.devices.mpu6502 import MPU
 raw=(ROOT/'reference/recovered/hunt_lc_d000_ffff.bin').read_bytes();r=random.Random(0xE9BA);fires=[];steps=[]
 def base():
  m=MPU();m.memory[0xd000:]=raw;m.memory[0xe6]=0x40;m.memory[0xedf9]=0;m.memory[0xedfa]=0
  m.memory[0xee0d:0xee0f]=[128,128];m.memory[0xedf7]=128
  # A distant hunter prevents unintended actor hits in the source routine.
  m.memory[0xedfd:0xee05]=[0,32,0,32,20,32,27,32];return m
 def call(m,pc):
  m.pc=pc;m.sp=255;m.stPush(1);m.stPush(255);count=0
  while m.pc!=0x200:
   m.step();count+=1;assert count<100000,hex(m.pc)
 def word(m,address,value):m.memory[address]=value&255;m.memory[address+1]=(value>>8)&255
 def get(m,address):return int.from_bytes(bytes(m.memory[address:address+2]),'little',signed=True)
 def pixel(m,x,y,value):
  address=0x4000+(y&7)*1024+((y>>3)&7)*128+(y>>6)*40+x//7
  if value:m.memory[address]|=1<<(x%7)
 for i in range(256):
  m=base();x=r.randrange(260);y=r.randrange(165);aim=i%8;m.memory[0xee05]=aim
  word(m,0xedfd,x);word(m,0xedff,y);m.memory[0xedf1]=10;m.memory[0xedf2]=0;m.memory[0xedf7]=0
  call(m,0xe6f3);fires.append({'hunter':[x,y],'aim':aim,'position':[get(m,0xee38),get(m,0xee3a)],'active':m.memory[0xedf7]>>7,'ammo':m.memory[0xedf1]+256*m.memory[0xedf2]})
  m=base();x=r.randrange(279);y=r.randrange(191);direction=i%8;hit=bool(i%3==0);point=[x+r.randrange(2),y+r.randrange(2)]
  word(m,0xee38,x);word(m,0xee3a,y);m.memory[0xee3c]=direction
  if hit:
   pixel(m,*point,1)
   m.memory[0xedf9]=1;m.memory[0xee6e]=x&255;m.memory[0xee76]=x>>8;m.memory[0xee7e]=y
   m.memory[0xee86]=(x+1)&255;m.memory[0xee8e]=(x+1)>>8;m.memory[0xee96]=y+1
  call(m,0xe295) # Draw the original XOR dot; E9BA erases it before sampling.
  call(m,0xe9ba)
  steps.append({'before':[x,y,direction,1],'occupied':point if hit else None,'after':[get(m,0xee38),get(m,0xee3a),direction,m.memory[0xedf7]>>7]})
 report={'source_sha256':hashlib.sha256(raw).hexdigest(),'fires':fires,'steps':steps,'scope':'Unmodified original muzzle and projectile advance routines; synthetic pixel obstacles, not a complete armed hunting replay'}
 (ROOT/'tests/fixtures/hunt_projectile_original.json').write_text(json.dumps(report,indent=2)+'\n');print('Original projectile:',len(fires),'muzzles,',len(steps),'advance/collision cases')
if __name__=='__main__':main()
