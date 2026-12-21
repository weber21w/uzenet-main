"""Replay NMI queue accounting against original bank-zero instructions."""
import json
from check_actor_scan import ROM,PRG,run,ROOT
from tas_clock_timing import replay_queue_inputs
cases=0
for clock in range(256):
 for pending in range(16):
  for frames in (1,2):
   mem=ROM.copy();mem[0x8000:0xa000]=PRG[:8192];mem[:2048]=[0]*2048
   tail=13;head=(tail+pending)&15;mem[9]=clock;mem[0x6e]=head;mem[0x6f]=tail
   for _ in range(frames):
    run(mem,0x804a,stop=0x80e1)
    mem[9]=max(0,mem[9]-1)
   for deferred in range(min(3,15-pending)+1):
    # Original interrupt ran before these entries were appended. The
    # replay sees the later head but must retain the same consumed tail.
    later_head=(head+deferred)&15
    actual=replay_queue_inputs(later_head,tail,clock,dict(before=frames,during=0),deferred=deferred)
    assert actual==mem[0x6f],(clock,pending,frames,deferred,actual,mem[0x6f])
    assert ((later_head-actual)&15)>=deferred
    cases+=1
report=dict(passed=True,cases=cases,scope='All byte clock values and queue lengths, one/two captured pre-health NMIs, wrapped queue pointers and up to three post-interrupt entries, versus original bank-zero drawing loop.')
(ROOT/'build/replay-queue1469-reference.json').write_text(json.dumps(report,indent=2)+'\n')
print('Passed',cases,'ROM queue timing cases')
