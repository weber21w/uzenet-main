"""Original-ROM counterfactual for an NMI at the actor scan return boundary."""
import json
from check_actor_scan import ROM,PRG,RAM,run,ROOT
from py65.devices.mpu6502 import MPU
cases=[]
for clock in (None,60):
 for boundary in ('after_third_actor','after_scan_return'):
  mem=ROM.copy();mem[:2048]=RAM[1468*2048:1469*2048]
  if clock is not None:mem[9]=clock
  cpu=MPU(memory=mem);cpu.pc=0xc49a;cpu.sp=0xfd
  actions=0;injected=False
  for _ in range(200000):
   if cpu.pc in (0x8fc0,0x9aab):actions+=1
   point=(cpu.pc==0x9983 and actions==3) if boundary=='after_third_actor' else cpu.pc==0xc4d5
   if point and not injected:
    bank=mem[0x8000:0xa000];mem[0x8000:0xa000]=PRG[:8192]
    # Isolate the NMI queue loop from the caller's live software stack.
    stack=mem[0x100:0x200]
    run(mem,0x804a,stop=0x80e1)
    mem[0x100:0x200]=stack;mem[0x8000:0xa000]=bank
    mem[9]=max(0,mem[9]-1);mem[5]=(mem[5]+1)&255;injected=True
   if cpu.pc==0xc4d5:break
   cpu.step()
  else:raise AssertionError(hex(cpu.pc))
  assert injected
  xy=[mem[0x480+88]//4,mem[0x500+88]//4]
  reference=list((RAM[1469*2048+0x480+88]//4,RAM[1469*2048+0x500+88]//4))
  if boundary=='after_scan_return' or clock==60:assert xy==reference,(clock,boundary,xy,reference)
  else:assert xy!=reference,(xy,reference)
  cases.append(dict(clock=clock,boundary=boundary,actions=actions,ghost_position=xy,reference_position=reference))
report=dict(passed=True,cases=cases,scope='Actual NES actor scan and NMI drawing instructions: interrupt after scan return versus prematurely after its third actor; health-reset no-drain controls.')
(ROOT/'build/scan-return1469-reference.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
