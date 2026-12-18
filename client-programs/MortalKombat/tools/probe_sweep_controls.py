"""Disambiguate back-kick controls by each native actor's action marker."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors/sweep-parity-opt';cases=[]
O.mkdir(parents=True,exist_ok=True)
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
 def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
 for _ in range(180):advance([])
 state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
 for owner in (0,1):
  for direction in (6,7):
   for gap in (40,56):
    assert core.retro_unserialize(state,len(state))
    for p in (0,1):core.retro_set_controller_port_device(p,1)
    for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,442+gap),(0xcc4a,0)):put(a,v)
    trace=[]
    for t in range(120):
     keys=[direction,8] if 20<=t<24 else [];picture=advance(keys if owner==0 else [],keys if owner==1 else [])
     if t in (28,35,44):picture.save(O/f'owner-{owner}-direction-{direction}-gap-{gap}-field-{t}.png')
     trace.append(dict(field=t-20,attacker_action=word(0xcafc+owner*256),victim_action=word(0xcafc+(1-owner)*256),health=word(0xcab6+(1-owner)*256),y=word(0xcb4c+(1-owner)*256),sound=word(0xfa32)))
    c=dict(owner=owner,direction=direction,gap=gap,damage=120-min(r['health'] for r in trace),action=trace[22]['attacker_action'],trace=trace);cases.append(c);print(owner,direction,gap,c['damage'],hex(c['action']),min(r['y'] for r in trace),flush=True)
capture(end=0,start=0,every=1,output='sweep-control-audit',resume=R/'build/strikes-johnny-cage/final.state',experiment=experiment)
(O/'control-audit.json').write_text(json.dumps(dict(source_sha256=EXPECTED,cases=cases),indent=2))
(O.parent/'sweep-control-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,cases=cases),indent=2))
