"""Isolate native diagonal kick hit windows from jump trajectory and reach.

Keep the attacker at a hittable altitude until contact, and track the target at
a fixed root distance. Entry delays are counted from the fresh kick input; the
native action marker separately records when the kick process actually starts.
"""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
fighters=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
for fighter in fighters:
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;memory=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(memory+a,2),'little')
  def put(a,v):C.memmove(memory+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
  for direction in (7,6):
   for key in (11,8):
    for phase in range(3):
     entries=[];start=32+phase
     for entry in [0,*range(20,33),48,64]:
      assert core.retro_unserialize(state,len(state))
      for port in (0,1):core.retro_set_controller_port_device(port,device)
      for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,642),(0xcc4a,0)):put(a,v)
      contact=None;action=None;health=120;checks=[]
      for t in range(140):
       if t>=start and contact is None:
        for a,v in ((0xcb4c,80),(0xcb4e,0),(0xcb44,0),(0xcb46,0),(0xcc48,word(0xcb48)+(48 if t>=start+entry else 200)),(0xcc4a,word(0xcb4a))):put(a,v)
       advance(([4,direction] if t<4 else [])+([key] if start<=t<start+4 else []))
       sp=word(0xca94);pc=word(sp+60)*65536+word(sp+62)
       if entry==64 and start<=t<start+45:checks.append(dict(field=t-start,remaining=word(0xcb02),return_pc=pc))
       if word(0xcafc) in (0x10b,0x10c) and action is None:action=t-start
       if pc in (0xbdda,0xbe38) and contact is None:contact=t-start
       health=min(health,word(0xcbb6))
      entries.append(dict(entry=entry,action=action,contact=contact,damage=120-health,miss_check_trace=checks))
     hits=[r for r in entries if r['damage']]
     assert hits,(fighter,direction,key,phase,'no contacts at controlled height')
     case=dict(fighter=fighter,direction=direction,key=key,phase=phase,first_contact=entries[0]['contact'],last_entry=max(r['entry'] for r in hits),entries=entries)
     assert entries[0]['damage']==23 and all(r['damage'] in (0,23) for r in entries)
     assert all(r['contact'] is not None for r in hits)
     cases.append(case);print(fighter,direction,key,phase,case['first_contact'],case['last_entry'],flush=True)
 capture(end=0,start=999999,output='air-kick-contact-'+fighter,resume=R/f'build/strikes-{fighter}/final.state',six_button=True,experiment=experiment)
(O/'air-kick-contact-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,method='Fixed native Y=80, zero vertical velocity before each field until contact, fixed root gap=48, delayed grounded target entry; native action marker included',cases=cases),indent=2))
