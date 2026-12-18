"""Measure native Scorpion departure/wrap/landing at several initial roots."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture
R=Path(__file__).resolve().parents[1]
def experiment(core,advance,saved,device):
    core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
    mem=core.retro_get_memory_data(2)
    for _ in range(180):advance([])
    baseline=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(baseline,len(baseline))
    result=[]
    for root in (410,442,500,550,620):
        assert core.retro_unserialize(baseline,len(baseline));core.retro_set_controller_port_device(0,device)
        for address,value in ((0xcb48,root),(0xcb4a,0),(0xcc48,742),(0xcc4a,0),(0xcab6,120),(0xcbb6,120)):
            C.memmove(mem+address,struct.pack('<H',value),2)
        trace=[]
        for tick in range(110):
            keys=[5] if 12<=tick<17 else [6,1] if 18<=tick<23 else []
            advance(keys);ram=C.string_at(mem,65536);words=struct.unpack('<32768H',ram)
            trace.append([words[a//2] for a in (0xcb48,0xcb4a,0xcb4c,0xcb4e,0xcc48,0xcab4,0xcaf6,0xcbb6)])
        result.append(dict(root=root,trace=trace))
        print(root,[(t-18,r[:3]) for t,r in enumerate(trace) if t>=18 and t<60 and (t==18 or abs(r[0]-trace[t-1][0])>30)],flush=True)
    (R/'build/actors/teleport-native.json').write_text(json.dumps(result,indent=2))
capture(end=0,start=999999,output='teleport-probe',resume=R/'build/strikes-scorpion/final.state',six_button=True,experiment=experiment)
