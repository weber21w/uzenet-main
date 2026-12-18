"""Observe real special inputs, motion, contact and process waits without ROM patches."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
from capture_mechanics import RUSHES
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
fighters=json.loads((O/'assets.json').read_text())['fighters'];cases=[];provenance=[]
# Correct the recovered six-button kick command; all other patterns are physical.
RUSHES[5]=[[7],[],[7,11]]
actions={0:{0x10d},1:{0x111},3:None,4:{0x112},5:{0x110},6:{0x109}}
for f in (0,1,3,4,5,6):
 name=fighters[f]
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;memory=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(memory+a,2),'little')
  def put(a,v):C.memmove(memory+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
  for facing in (0,1):
   for phase in range(3):
    for mode in ('hit','block','miss'):
     assert core.retro_unserialize(base,len(base))
     for port in (0,1):core.retro_set_controller_port_device(port,device)
     gap=400 if mode=='miss' else 140
     for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442+gap if facing else 442),(0xcb4a,0),(0xcc48,442 if facing else 442+gap),(0xcc4a,0),(0xcc4c,0 if mode=='miss' else 104)):put(a,v)
     pattern=[[7 if k==6 else 6 if k==7 else k for k in row] if facing else list(row) for row in RUSHES[f]]
     start=12+phase;last=start+(len(pattern)-1)*6;trace=[]
     for t in range(240):
      j=(t-start)//6;keys=pattern[j] if 0<=j<len(pattern) and (t-start)%6<5 else []
      if f==1 and start-6<=t<last+12:keys=list(set(keys+[0]))
      if mode=='miss':put(0xcc4c,-512) # A controlled offscreen target cannot intersect airborne specials.
      advance(keys,[0] if mode=='block' else [])
      sp=word(0xca94);osp=word(0xcb94)
      trace.append(dict(field=t,dispatch=word(0xcab4),action=word(0xcafc),pose=word(0xcaf6),x=word(0xcb48),xf=word(0xcb4a),y=word(0xcb4c),yf=word(0xcb4e),floor_y=word(0xcafe),vx=word(0xcb40),vxf=word(0xcb42),vy=word(0xcb44),vyf=word(0xcb46),camera=word(0xab9a),health=word(0xcbb6),opponent_action=word(0xcbfc),opponent_y=word(0xcc4c),opponent_x=word(0xcc48),opponent_xf=word(0xcc4a),return_pc=word(sp+60)*65536+word(sp+62),wait=word(sp+2),opponent_pc=word(osp+60)*65536+word(osp+62),main_clock=word(0x8882),video_clock=word(0x8892)))
     active=next((t for t in range(start,len(trace)) if trace[t]['action'] in actions[f]),None) if actions[f] else next((t for t in range(last,len(trace)) if trace[t]['dispatch']==0xb770),None)
     assert active is not None,(name,facing,phase,mode,'command failed')
     ready=next((t for t in range(active+1,len(trace)-2) if all(r['dispatch']==0xb7ac and r['action']==0x303 for r in trace[t:t+3])),None)
     contact=next((t for t in range(start,len(trace)) if trace[t]['health']<120),None)
     if mode=='miss':assert contact is None,(name,facing,phase,'miss connected')
     case=dict(fighter=name,facing=facing,phase=phase,mode=mode,command_field=start,active=active,contact=contact,ready=ready,damage=120-min(r['health'] for r in trace),trace=trace)
     cases.append(case);print(name,facing,phase,mode,'active',active,'contact',contact,'ready',ready,'damage',case['damage'],flush=True)
  (O/'native-rush-timing-working.json').write_text(json.dumps(cases,indent=2))
 capture(end=0,start=999999,output='native-rush-timing-'+name,resume=R/f'build/strikes-{name}/final.state',six_button=True,experiment=experiment)
 provenance.append(json.loads((R/'build'/('native-rush-timing-'+name)/'capture.json').read_text()))
(O/'native-rush-timing-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,world_x='(actor_x + signed_word_AB9A)*65536 + actor_x_fraction',provenance=provenance,cases=cases),indent=2))

(O/'native-rush-timing-working.json').unlink(missing_ok=True)
