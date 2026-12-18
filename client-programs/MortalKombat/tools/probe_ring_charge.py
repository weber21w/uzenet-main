"""Test charged/release commands omitted by the short motion probes."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture
R=Path(__file__).resolve().parents[1];O=R/'build/actors';results=[]
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 for _ in range(180):advance([])
 baseline=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(baseline,len(baseline))
 for hold in (60,120,240,360):
  for button in (0,1,8,9,10,11):
   for mode in ('release','back-charge'):
    assert core.retro_unserialize(baseline,len(baseline));core.retro_set_controller_port_device(0,device)
    for o,v in [(0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,642),(0xcc4a,0)]:C.memmove(mem+o,struct.pack('<H',v),2)
    trace=[]
    for t in range(hold+100):
     keys=([button] if mode=='release' else [6]) if 12<=t<hold+12 else ([6,button] if mode=='back-charge' and hold+12<=t<hold+17 else [])
     advance(keys);w=struct.unpack('<32768H',C.string_at(mem,65536));trace.append([w[o//2] for o in (0xcab4,0xcaf6,0xcbb6,0xcd40,0xcd42,0xce40,0xce42)])
    shots=sorted(set(r[3] for r in trace))
    results.append(dict(hold=hold,button=button,mode=mode,shots=shots,trace=trace))
    if any(shots):print(hold,button,mode,shots,flush=True)
capture(end=0,start=999999,output='ring-charge-probe',resume=R/'build/strikes-sonya/final.state',six_button=True,experiment=experiment)
(O/'ring-charge-reference.json').write_text(json.dumps(results,indent=2))
