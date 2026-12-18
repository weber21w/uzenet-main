"""Measure airborne kick startup and late-entry limits for every fighter."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
fighters=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
for fighter in fighters:
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
  memory=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(memory+a,2),'little')
  def put(a,v):C.memmove(memory+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
  for direction in ([],[7],[6]):
   rows=[]
   for entry in range(27):
    assert core.retro_unserialize(state,len(state))
    core.retro_set_controller_port_device(0,device)
    for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,642),(0xcc4a,0)):put(a,v)
    idle=word(0xcbb4);contact=None;health=120;holds=[]
    for t in range(100):
     if t>=32+entry and word(0xcbb4)==idle:
      put(0xcc48,word(0xcb48)+48);put(0xcc4a,word(0xcb4a))
     advance(([4]+direction if t<4 else [])+([11] if 32<=t<36 else []))
     if t>=32 and word(0xcbb4)!=idle and contact is None:contact=t-32
     health=min(health,word(0xcbb6))
     if entry==0:
      sp=word(0xca94);pc=word(sp+60)*65536+word(sp+62)
      if pc==0xbdda:holds.append(dict(field=t,wait=word(sp+2),y=word(0xcb4c)))
    rows.append(dict(entry=entry,contact=contact,damage=120-health,contact_holds=holds))
   hits=[r for r in rows if r['damage']]
   case=dict(fighter=fighter,direction=direction,startup=rows[0]['contact'],last_entry=max(r['entry'] for r in hits),entries=rows)
   cases.append(case);print(fighter,direction,case['startup'],case['last_entry'],flush=True)
 capture(end=0,start=999999,output='air-kick-window-'+fighter,resume=R/f'build/strikes-{fighter}/final.state',six_button=True,experiment=experiment)
(O/'air-kick-window-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,cases=cases),indent=2))
