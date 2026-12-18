"""Capture native directional kick startup at a fixed root for clean artwork."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
fighters=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
for name in fighters:
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;memory=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(memory+a,2),'little')
  def put(a,v):C.memmove(memory+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
  for kind,key in enumerate((11,8)):
   assert core.retro_unserialize(state,len(state))
   for port in (0,1):core.retro_set_controller_port_device(port,device)
   out=R/f'build/air-kick-startup-{name}-{kind}';out.mkdir(exist_ok=True);trace=[]
   for t in range(66):
    if t>=20:
     for a,v in [(0xcb48,500),(0xcb4a,0),(0xcb4c,80),(0xcb4e,0),(0xcb40,0),(0xcb42,0),(0xcb44,0),(0xcb46,0),(0xcc48,620),(0xcc4a,0)]:put(a,v)
    picture=advance(([4,7] if t<4 else [])+([key] if 32<=t<36 else []))
    if t>=32:
     snapshot=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(snapshot,len(snapshot));offset=16+65536+8192+1+4+16
     (out/f'{t:06d}.vdp').write_bytes(snapshot.raw[offset:offset+66848]);(out/f'{t:06d}.wram').write_bytes(snapshot.raw[16:16+65536]);picture.save(out/f'{t:06d}.png')
     trace.append(dict(field=t,pose=word(0xcaf6),frame_id=word(0xcb7a),action=word(0xcafc),x=word(0xcb48),y=word(0xcb4c)))
   assert trace[0]['action']==0x10b,(name,kind,'not a diagonal kick',trace[0])
   cases.append(dict(fighter=name,kind=kind,trace=trace));print(name,kind,[(r['field'],r['frame_id']) for r in trace[:12]],flush=True)

 capture(end=0,start=0,every=1,output='startup-probe-'+name,resume=R/f'build/strikes-{name}/final.state',six_button=True,experiment=experiment)
(O/'air-kick-startup-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,cases=cases,method='Jump direction selected before fixing X/Y and velocity; fresh diagonal kick, no contact'),indent=2))

