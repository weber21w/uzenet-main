"""Execute NES passive-health instructions and its NMI countdown independently."""
import sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
CPU=(ROOT/'build/characters/right-game.cpu').read_bytes()
PRG=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
BANK0=PRG[:8192]
assert CPU[0x9824:0x98a1]==PRG[8192+0x1824:8192+0x18a1], 'Captured health code differs from the ROM'
def health_step(clock,health,exits=(0,0),players=2,frames=1,before_frames=0,reset_frames=0):
 mem=list(CPU);mem[0xa5]=players-1;mem[9]=clock;mem[0xc248]=0x60
 for i,hp in enumerate(health):
  mem[0xa6+i]=3;mem[0xaa+i]=0;mem[0xf+i]=2 if exits[i] else 0
  mem[0xb2+i]=hp&255;mem[0xb4+i]=hp>>8
 def nmi():
  bank=mem[0x8000:0xa000];mem[0x8000:0xa000]=BANK0
  interrupt=MPU(memory=mem);interrupt.pc=0x8172
  while interrupt.pc!=0x8178:interrupt.step()
  mem[0x8000:0xa000]=bank
 for _ in range(before_frames):nmi()
 m=MPU(memory=mem);m.pc=0x9824;m.sp=0xfd
 reset_seen=False
 for _ in range(2500):
  if m.pc==0x98a1:break
  if m.pc==0x988b:
   reset_seen=True
   for _ in range(reset_frames):nmi()
  m.step()
 else:raise AssertionError(hex(m.pc))
 assert not reset_frames or reset_seen
 for _ in range(frames):nmi()
 return (mem[0xb2]+256*mem[0xb4],mem[0xb3]+256*mem[0xb5],mem[9])
if __name__=='__main__':
 for c in (0,1,30,59):print(c,health_step(c,(820,1)))
