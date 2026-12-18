"""Measure jump physics during diagonal kick contact, including block/miss.

Read the native actor velocities directly: raw X also includes camera rebasing.
The jump counter is a process-local counter, not a universal physics clock.
"""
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
  for direction in (7,6):
   for mode in ('hit','block','miss'):
    assert core.retro_unserialize(state,len(state))
    for port in (0,1):core.retro_set_controller_port_device(port,device)
    for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,642),(0xcc4a,0)):put(a,v)
    trace=[];contacted=False
    for t in range(115):
     if t>=32 and not contacted:
      put(0xcc48,word(0xcb48)+(200 if mode=='miss' else 48));put(0xcc4a,word(0xcb4a))
     advance(([4,direction] if t<4 else [])+([11] if 32<=t<36 else []),[0] if mode=='block' else [])
     sp=word(0xca94);pc=word(sp+60)*65536+word(sp+62)
     contacted|=pc==0xbdda
     trace.append(dict(field=t,x=word(0xcb48),xf=word(0xcb4a),y=word(0xcb4c),yf=word(0xcb4e),vx=word(0xcb40)*65536+word(0xcb42),vy=word(0xcb44)*65536+word(0xcb46),jump_counter=word(0xcac2),return_pc=pc,wait=word(sp+2),victim_health=word(0xcbb6),pose=word(0xcaf6),action=word(0xcafc),dispatch=word(0xcab4)))
     if direction==7 and mode=='hit' and 32<=t<=90:
      art=R/f'build/air-kick-art-{fighter}';art.mkdir(exist_ok=True)
      snapshot=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(snapshot,len(snapshot))
      offset=16+65536+8192+1+4+16
      (art/f'{t:06d}.wram').write_bytes(snapshot.raw[16:16+65536])
      (art/f'{t:06d}.vdp').write_bytes(snapshot.raw[offset:offset+66848])
    holds=[r for r in trace if r['return_pc']==0xbdda]
    assert any(r['vx'] for r in trace[:32]),(fighter,direction,mode,'no horizontal takeoff velocity')
    assert any(r['vy'] for r in trace[:32]),(fighter,direction,mode,'no vertical takeoff velocity')
    case=dict(fighter=fighter,direction=direction,mode=mode,damage=120-min(r['victim_health'] for r in trace),hold_fields=len(holds),trace=trace)
    if holds:
     assert mode!='miss'
     assert len({(r['y'],r['yf'],r['jump_counter']) for r in holds})==1,(fighter,direction,mode,holds)
     assert all(r['vx']==r['vy']==0 for r in holds),(fighter,direction,mode,'contact velocities')
     assert all(r['vx']==0 for r in trace[holds[0]['field']:]),(fighter,direction,mode,'horizontal drift after contact')
    cases.append(case);print(fighter,direction,mode,case['damage'],len(holds),flush=True)
 capture(end=0,start=999999,output='air-kick-motion-'+fighter,resume=R/f'build/strikes-{fighter}/final.state',six_button=True,experiment=experiment)
assert all(c['hold_fields']>0 for c in cases if c['mode']!='miss')
(O/'air-kick-motion-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,method='Controller-driven diagonal kick; target tracks at 48 source pixels until contact; direct actor velocity reads avoid camera rebasing',cases=cases),indent=2))
