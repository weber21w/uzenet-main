"""Execute NES dispatch and movement for the ghost approach to TAS hit 179."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
rom=list((ROOT/'build/characters/right-game.cpu').read_bytes())
prg=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
assert bytes(rom[0x8000:0xa000])==prg[8192:16384]
ram=(ROOT/'build/tas/reference.ram').read_bytes()

def execute(mem,pc,include_generators=False):
 m=MPU(memory=mem);m.pc=pc;m.sp=0xfd;mem[0x1fe:0x200]=[0xfe,0x7f];order=[]
 for _ in range(100000):
  if m.pc==0x7fff:return order
  if m.pc==0x8fc0:order.append(m.y)
  if include_generators and m.pc==0x9aab:order.append(m.y)
  m.step()
 raise AssertionError(hex(m.pc))

cases=[]
for tick in (141,159,177):
 mem=rom.copy();mem[:2048]=ram[tick*2048:(tick+1)*2048]
 after=ram[(tick+1)*2048:(tick+2)*2048]
 # Dispatch follows player movement and camera update. Supply only that
 # update's player coordinates; execute actual actor movement without stubs.
 for a in (0x480,0x500,0x21,0x23):mem[a]=after[a]
 execute(mem,0x8e05);order=execute(mem,0x98fd)
 pair=[s for s in order if s in (9,11)]
 assert pair==([11,9] if tick==141 else [9,11]),(tick,pair)
 for slot in (9,11):
  assert (mem[0x480+slot],mem[0x500+slot])==(after[0x480+slot],after[0x500+slot])
 cases.append(dict(update=tick+1,order=pair,ghost9=[mem[0x489]*2,mem[0x509]*2],ghost11=[mem[0x48b]*2,mem[0x50b]*2]))
tick=286
mem=rom.copy();mem[:2048]=ram[tick*2048:(tick+1)*2048]
after=ram[(tick+1)*2048:(tick+2)*2048]
for a in (0x480,0x500,0x21,0x23):mem[a]=after[a]
execute(mem,0x8e05);order=execute(mem,0x98fd,True)
assert order==[72,62],order
assert (mem[0x480+62],mem[0x500+62])==(36,164)
assert mem[0x600+62]==after[0x600+62]+1==18
cases.append(dict(update=287,order=order,grunt62=[72,328],cooldown_before_global_tick=18))
report=dict(passed=True,cases=cases,scope='Original dispatcher and actor moves for ghost approach and generator/grunt activation; not a full render-queue timing emulation')
(ROOT/'build/scheduler-reference.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
