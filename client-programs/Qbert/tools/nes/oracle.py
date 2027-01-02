"""Independent Python 6502 checks for native routines, with native video hooks.
This verifies gameplay execution, not NES PPU/APU emulation.
"""
import ctypes as C
from cpu6502 import CPU
MAPPED=list(range(256))+list(range(0x1c0,0x200))+list(range(0x400,0x800))
VIDEO={0xcb5d,0xcb89,0xe4c6,0x84a1,0x83e0,0x83e4,0xbfad,0xbfcb,0x8236,0x8265,0x832d}
class Bus:
 def __init__(self,rom,lib):self.rom=rom;self.ram=bytearray(2048);self.ram[:]=bytes(lib.NesRead(i) for i in range(2048))
 def __getitem__(self,at):return self.rom[at-0x8000] if at>=0x8000 else self.ram[at] if at<256 or 0x1c0<=at<0x200 or 0x400<=at<0x800 else 0
 def __setitem__(self,at,value):
  if at<256 or 0x1c0<=at<0x200 or 0x400<=at<0x800:self.ram[at]=value&255
 def target(self,frame):
  m=self.ram
  def valid(p):return m[0x53+p]<5 or m[0x53+p]>=12
  if not valid(0):return 1
  if not valid(1):return 0
  for i in range(2,9):
   if m[0x400+i] and m[0x611+i]==7:
    def dist(p):return abs(m[0x480+p]-m[0x480+i])+abs(m[0x460+p]-m[0x460+i])
    return int(dist(1)<dist(0))
  return frame&1
 def paint(self):
  stage=self.ram[0x49]%36;remaining=self[0x9ea4+stage];self.ram[0x8c]=remaining;self.ram[0x8d]=int(stage>=8)
  for i in range(56):
   if self.ram[0x700+i]&128:self.ram[0x700+i]=128|((self[(self[0xbead+2*(stage//4)]|self[0xbeae+2*(stage//4)]<<8)+1]>>6)&3)
 def board(self):
  level=(self.ram[0x49]//4)%9;at=self[0xbdab+2*level]|self[0xbdac+2*level]<<8;self.ram[0x700:0x778]=bytes(120)
  for row in range(7):
   for col in range(8):
    if self[at+row]&(128>>col):self.ram[0x700+row*8+col]=128
  self.paint()
def call(cpu,address,hooks):
 cpu.sp=255;cpu.push(255);cpu.push(254);cpu.pc=address;steps=0
 while cpu.pc!=65535:
  if cpu.pc in hooks:cpu.pc=(cpu.pull()|(cpu.pull()<<8))+1
  else:cpu.step()
  steps+=1;assert steps<16000

def initial_boards(rom,lib):
 lib.NesWrite.argtypes=[C.c_uint16,C.c_uint8]
 for stage in range(36):
  lib.QbertStartNetworkGame(stage//4,0x321);lib.NesWrite(0x49,stage);lib.NesBuildBoard()
  bus=Bus(rom,lib)
  for i in range(56):bus.ram[0x700+i]&=128
  cpu=CPU(bus);call(cpu,0xbe1c,{0xbfad})
  assert bytes(bus.ram[0x700:0x738])==bytes(lib.NesRead(0x700+i) for i in range(56)),('Original initial cube mask differs',stage)
  cpu=CPU(bus);cpu.x=stage;call(cpu,0x9e5d,{0x84a1})
  assert bus.ram[0x8c:0x8e]==bytes([lib.NesRead(0x8c),lib.NesRead(0x8d)]),('Original colour rules differ',stage)

def run(root,lib):
 rom=(root/'reference/nes/Qbert-USA.nes').read_bytes()[16:32784];size=lib.StateSize();saved=C.create_string_buffer(size);count=0
 lib.NesRead.argtypes=[C.c_uint16];lib.NesRead.restype=C.c_uint8;lib.NesCallAX.argtypes=[C.c_uint16,C.c_uint8,C.c_uint8];lib.NesCallAX.restype=C.c_uint8
 initial_boards(rom,lib)
 for level in range(9):
  lib.QbertStartNetworkGame(level,0x7654321)
  for tick in range(1200):
   d=(tick//23)%4;e=(tick//37)%4;lib.QbertSetPlayerInput(0,d==0,d==1,d==2,d==3,0,0);lib.QbertSetPlayerInput(1,e==3,e==2,e==1,e==0,0,0);lib.QbertTick()
   if tick%37:continue
   lib.Save(saved)
   for address,a,x in [(0x9c73,0,0),(0xc1f1,0,0),(0xb9c3,0,0),(0xc4e3,4+(tick%7)*8,0),(0xbf66,lib.NesRead(0x61),0)]:
    lib.Load(saved);bus=Bus(rom,lib);cpu=CPU(bus);cpu.a=a;cpu.x=x;cpu.sp=255;cpu.i=0;cpu.push(255);cpu.push(254);cpu.pc=address;steps=0
    while cpu.pc!=65535:
     pc=cpu.pc
     if pc==0x9f25:bus.ram[0x52]=bus.target(lib.Frame())
     if pc==0x9f2b:bus.ram[0x52]=lib.Primary()
     hook=pc in VIDEO or pc in [0xbc24,0xbe1c,0xcbc3] or pc==0xb9c3 and lib.Shield(bus.ram[0x52]&1)
     if hook:
      if pc==0xbc24:bus.board()
      elif pc==0xbe1c:bus.paint()
      elif pc==0xcbc3:cpu.a=cpu.nz(bus.ram[0x1c]&127)
      cpu.pc=(cpu.pull()|(cpu.pull()<<8))+1
     else:cpu.step()
     steps+=1;assert steps<8192,(hex(address),hex(cpu.pc))
    result=lib.NesCallAX(address,a,x)
    assert result==cpu.a,('Return differs',level,tick,hex(address),result,cpu.a)
    differences=[(hex(at),lib.NesRead(at),bus[at]) for at in MAPPED if lib.NesRead(at)!=bus[at]]
    assert not differences,('6502 oracle differs',level,tick,hex(address),differences[:16])
    count+=1
   lib.Load(saved)
 return count
