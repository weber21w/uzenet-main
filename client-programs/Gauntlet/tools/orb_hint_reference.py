"""Capture the original orb panel writes, independently executing NES $8e45."""
from pathlib import Path
import sys
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
sys.path.insert(0,str(ROOT/'tools'))
from export_level import RGB
class Memory(list):
 def __init__(self,cpu,ppu):super().__init__(cpu);self.ppu=bytearray(ppu);self.address=0;self.high=True
 def __getitem__(self,a):
  if a==0x2002:self.high=True;return 128
  return super().__getitem__(a)
 def __setitem__(self,a,v):
  if a==0x2006:
   if self.high:self.address=v<<8
   else:self.address=(self.address&0xff00)|v
   self.high=not self.high
  elif a==0x2007:
   self.ppu[self.address&0x3fff]=v;self.address+=32 if self[0x2000]&4 else 1
  super().__setitem__(a,v)
def capture(count,eligible,clue=0,keys=(0,0),blank_clue=False,render=True):
 cpu=(ROOT/'build/routes/M025026.cpu').read_bytes();ppu=(ROOT/'build/routes/M025026.ppu').read_bytes()
 m=Memory(cpu,ppu);m[0xa5]=count-1;m[0xa6]=64 if eligible&1 else 32;m[0xa7]=64 if eligible&2 else 32
 m[0xc5]=32|clue;m[0xd8],m[0xd9]=keys
 # Clear only the two content panels, preserving the original frame/portrait.
 for col in (2,22):
  for row in range(6,18):m.ppu[0x2000+row*32+col:0x2000+row*32+col+8]=bytes([63])*8
 for who in range(count):m.ppu[0x2202+who*20:0x220a+who*20]=bytes([0xca])*8
 c=MPU(memory=m);c.pc=0x8e45
 for _ in range(200000):
  if c.pc==0x8eb2:break
  c.step()
 else:raise AssertionError(hex(c.pc))
 if blank_clue:
  for who in range(count):m.ppu[0x2202+who*20:0x220a+who*20]=bytes([0xca])*8
 if not render:return None,m
 image=Image.new('RGB',(256,240));pixels=image.load();p=m.ppu
 for y in range(240):
  for x in range(256):
   tx,ty=x//8,y//8;t=p[0x2000+ty*32+tx];attr=p[0x23c0+ty//4*8+tx//4];pal=(attr>>(((ty&2)*2)+(tx&2)))&3
   bit=7-x%8;row=y%8;v=((p[4096+t*16+row]>>bit)&1)|(((p[4096+t*16+row+8]>>bit)&1)<<1)
   pixels[x,y]=RGB[p[0x3f00+(pal*4+v if v else 0)]&63]
 return image,m
if __name__=='__main__':
 out=ROOT/'build/presentation2';out.mkdir(exist_ok=True)
 for i,(count,mask) in enumerate(((1,0),(1,1),(2,0),(2,1),(2,2),(2,3))):
  im,m=capture(count,mask);im.save(out/f'hint-{i}.png');(out/f'hint-{i}.ppu').write_bytes(m.ppu)
 print('Six original hint variants captured')
