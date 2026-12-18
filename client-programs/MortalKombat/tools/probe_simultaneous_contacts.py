"""Unpatched same-character duels; distinguish interruption, reach and ordering.

Both fighters use real punch/kick input. Initial roots/health are controlled;
matching characters remove the different-character hurtbox confound.
"""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
from capture_mechanics import FIGHTERS
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[];provenance=[]
native_ids=(0,1,5,6,2,3,4)
for fighter,name in enumerate(FIGHTERS):
 def experiment(core,advance,saved,device):
    core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
    def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
    def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
    for _ in range(180):advance([])
    assert word(0xcb80)==word(0xcc80)==native_ids[fighter],(fighter,'fixture actors differ')
    base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
    for face in (0,1):
     for attack,key in (('hp',10),('hk',11)):
      for gap in (40,56,72):
       for lead in (-3,-1,0,1,3):
        assert core.retro_unserialize(base,len(base))
        for port in (0,1):core.retro_set_controller_port_device(port,device)
        for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442+gap if face else 442),(0xcb4a,0),
                    (0xcc48,442 if face else 442+gap),(0xcc4a,0)):put(a,v)
        trace=[]
        for field in range(100):
            advance([key] if 12<=field<15 else [],[key] if 12+lead<=field<15+lead else [])
            trace.append(dict(field=field,p1_hp=word(0xcab6),p2_hp=word(0xcbb6),p1_pending=word(0xcab8),
                              p2_pending=word(0xcbb8),p1_action=word(0xcafc),p2_action=word(0xcbfc),
                              p1_pose=word(0xcaf6),p2_pose=word(0xcbf6)))
        contacts=[next((q['field'] for q in trace if q[f'p{i}_pending'] or q[f'p{i}_hp']<120),None) for i in (1,2)]
        damage=[120-min(q[f'p{i}_hp'] for q in trace) for i in (1,2)]
        cases.append(dict(fighter=fighter,name=name,facing=face,attack=attack,gap=gap,p2_start_lead=lead,
                          contacts=contacts,damage=damage,trace=trace))
        print(fighter,face,attack,gap,lead,'damage',damage,'contacts',contacts,flush=True)
 folder='native-simultaneous-contacts-'+name
 capture(end=0,start=999999,output=folder,resume=R/f'build/throw-pair-{fighter}-{fighter}/final.state',six_button=True,experiment=experiment)
 provenance.append(json.loads((R/'build'/folder/'capture.json').read_text()))
(O/'native-simultaneous-contacts-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,method=__doc__,provenance=provenance,cases=cases),indent=2))
