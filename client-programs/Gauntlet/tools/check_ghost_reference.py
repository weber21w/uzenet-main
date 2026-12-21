"""Execute NES center-contact and camera routines using captured TAS state."""
import json, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU

rom=list((ROOT/'build/characters/right-game.cpu').read_bytes())
ram=(ROOT/'build/tas/reference.ram').read_bytes()
# Verify the routines against the supplied ROM, not just a captured CPU image.
prg=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
for start,end in ((0x81d6,0x8385),(0x8e05,0x8ed6)):
 assert bytes(rom[start:end])==prg[8192+start-0x8000:8192+end-0x8000]
assert bytes(rom[0xa4db:0xa54c]) in prg

def execute(mem,pc):
 m=MPU(memory=mem);m.x=0;m.pc=pc;m.sp=0xfd
 mem[0x1fe:0x200]=[0xfe,0x7f]
 for _ in range(5000):
  if m.pc==0x7fff:return m.a
  m.step()
 raise AssertionError(hex(m.pc))

cases=[]
for tick in (109,110,178,708):
 for cooldown in (0,18,255):
  for firing in (False,True):
   mem=rom.copy();mem[:2048]=ram[tick*2048:(tick+1)*2048]
   slot=85 if tick==708 else 9 if tick==178 else 4
   initial_health=mem[0xb2]+256*mem[0xb4]
   mem[0x600+slot]=cooldown
   if firing:mem[0x0f]|=0x10
   # Stub sound dispatch and object removal only; execute real spatial lookup.
   mem[0xc248]=0x60
   mem[0xabed:0xabf3]=[0xa9,0,0x99,0,4,0x60]
   execute(mem,0x81d6)
   hit=tick in (110,178,708) and not firing
   assert mem[0xb2]+256*mem[0xb4]==initial_health-27*hit
   assert mem[0x400+slot]==(0 if hit else 0x12)
   cases.append(dict(update=tick+1,cooldown=cooldown,firing=firing,hit=hit))

for wrap in (False,True):
 for px in range(0,512,2):
  mem=rom.copy();mem[:2048]=ram[:2048]
  mem[0x480]=px//2;mem[0x23]=0;mem[0xc4]=32 if wrap else 0
  execute(mem,0x8e05)
  expected=(px//2-61)&255 if wrap else max(0,min(136,px//2-61))
  assert mem[0x5f]==expected,(wrap,px,mem[0x5f],expected)

lookup_cases=0
for kind in (0x12,0x35):
 for ox in (0,4,8,164,248,252):
  for dx in range(-2,11):
   for dy in range(-2,11):
    mem=rom.copy();mem[:2048]=[0]*2048
    mem[0x100:0x120]=[128]*32;mem[0x100+(ox>>3)]=9
    mem[0x389]=128;mem[0x409]=kind;mem[0x489]=ox;mem[0x509]=68
    cx=(ox+dx)&255;cy=68+dy
    mem[0x88]=cx;mem[0x89]=cy;mem[0x76]=0;mem[0x73]=128
    found=execute(mem,0xa4db)
    hit=cx>=ox and cx-ox<(5 if kind==0x35 else 9) and 0<=dy<9
    assert found==(kind if hit else 0),(kind,ox,dx,dy,found)
    assert mem[0x88]==(ox if hit else cx&248),(kind,ox,dx,dy)
    # The routine returns the first matching kind in A.
    # A hit also leaves the exact object's Y instead of rounding to a metatile.
    assert mem[0x89]==(68 if hit else cy&248),(kind,ox,dx,dy)
    lookup_cases+=1
report=dict(passed=True,ghost_cases=cases,camera_cases=512,lookup_edge_cases=lookup_cases,
 scope='Original ordered center lookup bounds, key half-width, ghost709 damage/firing/cooldown and room camera wrap; complete multiplayer parity remains unverified')
(ROOT/'build/ghost-reference.json').write_text(json.dumps(report,indent=2))
print('NES ghost contact:',len(cases),'cases; lookup:',lookup_cases,'cases; camera bounds:512 passed')
