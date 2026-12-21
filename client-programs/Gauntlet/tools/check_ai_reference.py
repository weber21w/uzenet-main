"""Execute original NES pursuit, demon alignment and generator routines."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
rom=list((ROOT/'build/monsters/mapped.cpu').read_bytes())
def cpu(pc):
 m=MPU(memory=rom.copy());m.pc=pc;m.sp=0xfd;m.memory[0x1fe:0x200]=[0xfe,0x7f];return m
def run(m,end=0x7fff):
 for _ in range(2000):
  if m.pc==end:return
  m.step()
 raise AssertionError(hex(m.pc))
cases=0
for direction in range(8):
 for free in range(256):
  m=cpu(0x8fff);m.a=free;m.x=direction;run(m,0x9013)
  mask=rom[0x9ecf+direction];remaining=free&mask&0x55
  want=direction if free&mask==mask else remaining.bit_length()-1 if remaining else 8
  assert m.memory[0x87]==want,(direction,free,want,m.memory[0x87]);cases+=1
alignment=0
for direction in range(8):
 for x,y in ((64,0),(64,3),(64,4),(64,-4),(64,-5),(64,64),(64,67),(64,68),(64,60),(64,59)):
  m=cpu(0x8ed6);m.y=2;m.memory[0x76]=0;m.memory[0x81]=direction
  m.memory[0x480]=64;m.memory[0x500]=64;m.memory[0x482]=(64+x)&255;m.memory[0x502]=(64+y)&255
  run(m)
  want=((abs(y)-abs(x)+4)&255)<8 if direction&1 else ((x+4)&255)<8 or ((y+4)&255)<8
  assert (m.a==0)==want,(direction,x,y,m.a);alignment+=1
for slot in (0,1,2):
 m=cpu(0xa951);mem=m.memory;mem[0x300:0x380]=[0]*128
 mem[0x88]=16;mem[0x89]=10;mem[0x73]=3;mem[0x108]=slot
 mem[0x380+slot]=128;mem[0x400+slot]=0x13;mem[0x480+slot]=64;mem[0x500+slot]=40
 run(m);assert m.a==(0 if slot<2 else 0x13),(slot,m.a)
contacts=0
for x in range(16):
 for y in range(16):
  m=cpu(0x90eb);m.memory[0x83]=x;m.memory[0x84]=y
  for _ in range(8):
   if m.pc in (0x90f7,0x9120):break
   m.step()
  assert (m.pc==0x9120)==(x<10 and y<10),(x,y,m.pc)
  contacts+=1
generators=[]
for kind in range(0x1c,0x25):
 for flags in (0,1,2,3):
  m=cpu(0x9aab);mem=m.memory;m.y=2;mem[0x73]=2;mem[0x65]=3;mem[0x383]=4
  mem[0x402]=kind;mem[0x482]=40;mem[0x502]=40;mem[5]=255;mem[0xc7]=flags
  mem[0xa8e1:0xa8e4]=[0xa9,255,0x60] # all eight spawn directions clear
  mem[0xc8f7:0xc8fa]=[0xa0,3,0x60] # allocation/render bookkeeping only
  mem[0xa80a]=0x60
  run(m)
  family=(kind-0x1c)//3;delay=128 if family<2 and flags&(1<<family) else 64
  assert mem[0x602]==delay and mem[0x603]==16 and mem[0x583]==(kind-0x1c)%3+1
  generators.append(dict(kind=kind,flags=flags,cooldown=delay,spawn_hp=mem[0x583]))
report=dict(passed=True,pursuit_masks=cases,demon_alignment_cases=alignment,generators=generators,
 player_records_skipped_by_monster_obstacle_lookup=True,contact_threshold_cases=contacts,
 limits='128 shared object records including two players; four independent demon projectiles',
 limitation='NES scheduling/render queue and unsupported enemy types are not certified equivalent')
p=ROOT/'build/ai-reference.json';p.write_text(json.dumps(report,indent=2));print(json.dumps({k:v for k,v in report.items() if k!='generators'},indent=2))
