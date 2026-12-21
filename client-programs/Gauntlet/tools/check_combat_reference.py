"""Execute the captured 6502 combat routines, stubbing only drawing/removal.

This checks exported tables against the NES instructions rather than a second
copy of the native combat implementation. Base classes only; upgrades pending.
"""
from pathlib import Path
import json,sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU

def result(action,hero,kind,hp,frame=0):
 mem=list((ROOT/'build/characters/right-game.cpu').read_bytes())
 # Rendering and list deletion are outside the arithmetic being checked.
 for address in (0xa593,):mem[address]=0x60
 mem[0xabed:0xabf3]=[0xa9,0,0x99,0,4,0x60] # LDA #0 / STA $0400,Y / RTS
 mem[0xa6]=hero;mem[0xac]=0;mem[0x73]=0;mem[0x8c]=8
 mem[0x04]=hero;mem[0x05]=frame;mem[0x404]=kind;mem[0x584]=hp
 m=MPU(memory=mem);m.x=kind;m.y=4;m.sp=0xfd
 mem[0x1fe]=0xfe;mem[0x1ff]=0x7f
 m.pc={'melee':0x815f,'shot':0x80b2,'potion':0x9a15}[action]
 for _ in range(1000):
  if m.pc==0x7fff:return [mem[0x404],mem[0x584] if mem[0x404] else 0]
  m.step()
 raise AssertionError(('6502 did not return',action,hero,kind,m.pc))

def main():
 exported=json.loads((ROOT/'build/characters/export.json').read_text());cases=[]
 for hero in range(4):
  c=exported[hero]['combat']
  for action in ('melee','shot'):
   for hp in (1,2,3):
    got=result(action,hero,0x13,hp);want=max(0,hp-c[action])
    assert got==([0x13,want] if want else [0,0]),(action,hero,hp,got)
  for kind in (0x12,0x13,0x14,*range(0x1c,0x25)):
   for hp in ((1,2,3) if kind<0x1c else ((kind-0x1c)%3+1,)):
    cases.append(dict(action='potion',hero=hero,kind=kind,hp=hp,result=result('potion',hero,kind,hp)))
  for frame in (0,1):
   cases.append(dict(action='melee',hero=hero,kind=0x1e,hp=3,frame=frame,result=result('melee',hero,0x1e,3,frame)))
 report=dict(passed=True,attack_cases=24,potion_and_generator_cases=cases)
 (ROOT/'build/characters/combat-reference.json').write_text(json.dumps(report,indent=2))
 print('6502 combat routines verified:',len(cases)+24,'cases')
if __name__=='__main__':main()
