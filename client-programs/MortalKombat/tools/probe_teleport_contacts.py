"""Measure Scorpion teleport contact, block and recovery against the source ROM."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';results=[]
columns=['action','pose','victim_action','health','x','xf','y','yf','victim_x','victim_xf','vx','vy','field','wait']
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 for _ in range(180):advance([])
 base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
 for root in (410,442,500,550,620):
  for phase in range(3):
   for mode in ('hit','block'):
    assert core.retro_unserialize(base,len(base))
    for port in (0,1):core.retro_set_controller_port_device(port,device)
    for a,v in ((0xcb48,root),(0xcb4a,0),(0xcc48,742),(0xcc4a,0),(0xcc4c,104),(0xcab6,120),(0xcbb6,120)):
     C.memmove(mem+a,struct.pack('<H',v),2)
    trace=[]
    for t in range(125):
     advance([5] if 12+phase<=t<17+phase else [6,1] if 18+phase<=t<23+phase else [],[0] if mode=='block' else [])
     w=struct.unpack('<32768H',C.string_at(mem,65536));sp=w[0xca94//2]
     trace.append([w[a//2] for a in (0xcab4,0xcaf6,0xcbb4,0xcbb6,0xcb48,0xcb4a,0xcb4c,0xcb4e,0xcc48,0xcc4a,0xcb40,0xcb42,0x8892,(sp+2)&65535)])
    trace=trace[18+phase:];contact=next((i for i,r in enumerate(trace) if r[3]<120),None)
    ready=next((i for i,r in enumerate(trace[1:],1) if r[0] in (0xb7ac,0xb798)),None)
    results.append(dict(root=root,phase=phase,mode=mode,contact=contact,recovery=ready,damage=120-min(r[3] for r in trace),trace=trace))
    print(root,phase,mode,contact,ready,results[-1]['damage'],flush=True)
capture(end=0,start=999999,output='teleport-contact-probe',resume=R/'build/strikes-scorpion/final.state',six_button=True,experiment=experiment)
(O/'teleport-contact-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,columns=columns,cases=results),indent=2))
