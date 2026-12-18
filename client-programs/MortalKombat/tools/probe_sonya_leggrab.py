"""Test Sonya's source Down + punch + low-kick command with real inputs."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
 def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
 for _ in range(180):advance([])
 assert (word(0xcb80),word(0xcc80))==(6,5),'Expected Sonya / Sub-Zero fixture'
 base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
 for face in (0,1):
  for phase in range(3):
   for hp in (1,120):
    for gap in (40,80,140):
     for mode in ('hit','block','jump'):
      assert core.retro_unserialize(base,len(base))
      for port in (0,1):core.retro_set_controller_port_device(port,device)
      for a,v in ((0xcab6,120),(0xcbb6,hp),(0xcb48,442+gap if face else 442),(0xcb4a,0),
                  (0xcc48,442 if face else 442+gap),(0xcc4a,0)):put(a,v)
      trace=[]
      for field in range(160):
       keys=[5,10,8] if 12+phase<=field<15+phase else []
       target=[0] if mode=='block' else [4] if mode=='jump' and 6+phase<=field<9+phase else []
       advance(keys,target);sp=word(0xca94)
       trace.append(dict(field=field,hp=word(0xcbb6),pending=word(0xcbb8),lethal=word(0xab28),
                         action=word(0xcafc),dispatch=word(0xcab4),pose=word(0xcaf6),
                         x=word(0xcb48),xf=word(0xcb4a),y=word(0xcb4c),yf=word(0xcb4e),
                         vx=word(0xcb40),vxf=word(0xcb42),camera=word(0xab9a),
                         pc=word(sp+60)*65536+word(sp+62),target_action=word(0xcbfc),
                         target_x=word(0xcc48),target_y=word(0xcc4c),target_pose=word(0xcbf6)))
      active=next((q['field'] for q in trace if q['action']==0x117),None)
      assert active is not None,(face,phase,hp,gap,mode,'source leg command rejected')
      ready=next((t for t in range(active+1,len(trace)-2) if all(q['dispatch']==0xb7ac for q in trace[t:t+3])),None)
      contact=next((q['field'] for q in trace if q['pending'] or q['hp']<hp),None)
      damage=hp-min(q['hp'] for q in trace)
      cases.append(dict(facing=face,phase=phase,initial_hp=hp,gap=gap,mode=mode,active=active,
                        ready=ready,contact=contact,damage=damage,trace=trace))
      print(face,phase,hp,gap,mode,'active',active,'contact',contact,'damage',damage,'ready',ready,flush=True)
capture(end=0,start=999999,output='native-sonya-leggrab',resume=R/'build/strikes-sonya/final.state',six_button=True,experiment=experiment)
(O/'native-sonya-leggrab-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,source_actor_ids=[6,5],
 method=__doc__,provenance=json.loads((R/'build/native-sonya-leggrab/capture.json').read_text()),cases=cases),indent=2))
