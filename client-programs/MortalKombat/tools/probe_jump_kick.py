"""Measure native airborne kick contact after controlled late target entry."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
rows=[]
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
 memory=core.retro_get_memory_data(2)
 def word(a):return int.from_bytes(C.string_at(memory+a,2),'little')
 def put(a,v):C.memmove(memory+a,struct.pack('<H',v&65535),2)
 for _ in range(180):advance([])
 state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
 for direction in ([],[7],[6]):
  for entry in (0,2,4,6,10,14,18,22,26):
   assert core.retro_unserialize(state,len(state));core.retro_set_controller_port_device(0,device)
   for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,642),(0xcc4a,0)):put(a,v)
   idle=word(0xcbb4);trace=[]
   for t in range(150):
    # Jump starts at 0; kick at 32. Keep the target distant until entry.
    if t>=32+entry and word(0xcbb4)==idle:put(0xcc48,word(0xcb48)+48);put(0xcc4a,word(0xcb4a))
    keys=([4]+direction if t<4 else [])+([11] if 32<=t<36 else [])
    advance(keys)
    trace.append([word(a) for a in (0xcab4,0xcaf6,0xcb4c,0xcbb4,0xcbb6,0xcc48,0xcc4c)])
   row=dict(direction=direction,entry=entry,contact=next((t-32 for t,r in enumerate(trace) if t>=32 and r[3]!=idle),None),damage=120-min(r[4] for r in trace),trace=trace)
   rows.append(row);print(direction,entry,row['contact'],row['damage'],flush=True)
capture(end=0,start=999999,output='jump-kick-probe',resume=R/'build/strikes-sub-zero/final.state',resume_frame=4500,six_button=True,experiment=experiment)
(O/'jump-kick-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,columns=['action','pose','y','victim_action','victim_health','victim_x','victim_y'],cases=rows),indent=2))
