"""Native command acceptance, including history, timeout and both facings."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture
R=Path(__file__).resolve().parents[1];O=R/'build/actors';results=[]
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 for _ in range(180):advance([])
 baseline=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(baseline,len(baseline))
 for facing in (0,1):
  back=7 if facing else 6
  for name,events in [('ring',[(12,[10]),(16,[back]),(20,[back,1])]),('plain',[(16,[back]),(20,[back,1])]),('expired',[(12,[10]),(50,[back]),(54,[back,1])]),('kick-between',[(12,[10]),(15,[11]),(18,[back]),(22,[back,1])]),('lp-between',[(12,[10]),(15,[1]),(18,[back]),(22,[back,1])]),('block-between',[(12,[10]),(15,[0]),(18,[back]),(22,[back,1])]),('back-first',[(12,[back]),(16,[back,10]),(20,[back,1])])]:
   assert core.retro_unserialize(baseline,len(baseline));core.retro_set_controller_port_device(0,device)
   for o,v in [(0xcab6,120),(0xcbb6,120),(0xcb48,642 if facing else 442),(0xcb4a,0),(0xcc48,442 if facing else 642),(0xcc4a,0)]:C.memmove(mem+o,struct.pack('<H',v),2)
   velocities=[]
   for t in range(150):
    keys=next((keys for start,keys in events if start<=t<start+2),[]);advance(keys)
    velocities.append(int.from_bytes(C.string_at(mem+0xcd40,2),'little'))
   result=dict(facing=facing,name=name,events=events,ring=any(velocities));results.append(result);print(result,flush=True)
capture(end=0,start=999999,output='ring-commands',resume=R/'build/strikes-sonya/final.state',six_button=True,experiment=experiment)
(O/'ring-command-reference.json').write_text(json.dumps(results,indent=2))
