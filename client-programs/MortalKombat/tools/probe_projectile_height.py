"""Diagnostic native projectile/jump traces; action changes are not hit proofs."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];results=[]
for fighter in ('sub-zero','scorpion'):
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
  mem=core.retro_get_memory_data(2)
  for _ in range(180):advance([])
  base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
  def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
  def write(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for delay in range(0,61,2):
   assert core.retro_unserialize(base,len(base))
   for p in (0,1):core.retro_set_controller_port_device(p,device)
   for a,v in ((0xcb48,442),(0xcb4a,0),(0xcc48,582),(0xcc4a,0),(0xcab6,120),(0xcbb6,120)):write(a,v)
   action_transition=None;trace=[]
   for t in range(100):
    keys=([6] if 12<=t<17 else [5] if 18<=t<23 else [7,1] if 24<=t<29 else []) if fighter=='sub-zero' else ([6] if 12<=t<17 else [6,1] if 24<=t<29 else [])
    advance(keys,[4,6] if delay<=t<delay+4 else [])
    trace.append([word(a) for a in (0xcbb4,0xcbb6,0xcc4c,0xcd48,0xcd4c,0xcc48)])
    if action_transition is None and word(0xcbb4)==46960:action_transition=t
   results.append(dict(fighter=fighter,jump_delay=delay,action_transition=action_transition,trace=trace))
   print(fighter,delay,action_transition,flush=True)
 capture(end=0,start=999999,output='projectile-height-'+fighter,resume=R/f'build/strikes-{fighter}/final.state',six_button=True,experiment=experiment)
(R/'build/actors/projectile-height-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,cases=results),indent=2))
