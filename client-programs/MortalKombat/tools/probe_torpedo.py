"""Torpedo outcomes at legal positions with real opponent movement/guard input."""
import ctypes as C,hashlib,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]

def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;memory=core.retro_get_memory_data(2)
 def word(a):return int.from_bytes(C.string_at(memory+a,2),'little')
 def put(a,v):C.memmove(memory+a,struct.pack('<H',v&65535),2)
 for _ in range(180):advance([])
 base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
 for facing in (0,1):
  for phase in range(3):
   for gap in (80,140,240):
    for mode in ('hit','block','duck','duck-block','jump','walk-away','jump-away'):
     assert core.retro_unserialize(base,len(base))
     for port in (0,1):core.retro_set_controller_port_device(port,device)
     for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442+gap if facing else 442),(0xcb4a,0),(0xcc48,442 if facing else 442+gap),(0xcc4a,0)):put(a,v)
     start=12+phase;trace=[];snapshots={};canonical=not facing and not phase and ((gap==140 and mode in ('hit','block')) or (gap==240 and mode in ('duck','walk-away','jump')))
     for t in range(200):
      j=(t-start)//6;pattern=[[7 if facing else 6],[],[7 if facing else 6],[6 if facing else 7]]
      keys=pattern[j] if 0<=j<len(pattern) and (t-start)%6<5 else []
      other=[0] if mode=='block' else [5] if mode=='duck' else [5,0] if mode=='duck-block' else [6 if facing else 7] if mode=='walk-away' else ([4]+([6 if facing else 7] if mode=='jump-away' else [])) if mode in ('jump','jump-away') and 24+phase<=t<28+phase else []
      advance(keys,other);sp=word(0xca94);osp=word(0xcb94)
      trace.append(dict(field=t,action=word(0xcafc),dispatch=word(0xcab4),pose=word(0xcaf6),x=word(0xcb48),xf=word(0xcb4a),y=word(0xcb4c),yf=word(0xcb4e),floor_y=word(0xcafe),vx=word(0xcb40),vxf=word(0xcb42),vy=word(0xcb44),vyf=word(0xcb46),camera=word(0xab9a),health=word(0xcbb6),opponent_action=word(0xcbfc),opponent_dispatch=word(0xcbb4),opponent_pose=word(0xcbf6),opponent_x=word(0xcc48),opponent_xf=word(0xcc4a),opponent_y=word(0xcc4c),opponent_yf=word(0xcc4e),opponent_floor=word(0xcbfe),opponent_vx=word(0xcc40),opponent_vxf=word(0xcc42),opponent_vy=word(0xcc44),opponent_vyf=word(0xcc46),return_pc=word(sp+60)*65536+word(sp+62),wait=word(sp+2),opponent_pc=word(osp+60)*65536+word(osp+62),main_clock=word(0x8882),video_clock=word(0x8892)))
      if canonical and t>=start+16:
       raw=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(raw,len(raw));snapshots[t]=raw.raw
     active=next(t for t,row in enumerate(trace) if row['action']==0x112)
     ready=next((t for t in range(active+1,len(trace)-2) if all(row['action']==0x303 and row['dispatch']==0xb7ac for row in trace[t:t+3])),None)
     contact=next((t for t,row in enumerate(trace) if row['health']<120),None);damage=120-min(row['health'] for row in trace)
     folder=None;frames=[]
     if canonical:
      assert ready is not None;folder=f'native-torpedo-{mode}-{gap}';dest=R/'build'/folder;dest.mkdir(exist_ok=True)
      for t in range(active-1,ready+3):
       raw=snapshots[t];off=16+65536+8192+1+4+16;vdp=raw[off:off+66848]
       (dest/f'{t:06}.wram').write_bytes(raw[16:65552]);(dest/f'{t:06}.vdp').write_bytes(vdp)
       frames.append(dict(field=t,vdp_sha256=hashlib.sha256(vdp).hexdigest()))
     cases.append(dict(facing=facing,phase=phase,gap=gap,mode=mode,active=active,ready=ready,contact=contact,damage=damage,folder=folder,frames=frames,trace=trace))
     print(facing,phase,gap,mode,'damage',damage,'duration',None if ready is None else ready-active,flush=True)
  (O/'native-torpedo-working.json').write_text(json.dumps(cases,indent=2))
capture(end=0,start=999999,output='native-torpedo-probe',resume=R/'build/strikes-raiden/final.state',six_button=True,experiment=experiment)
provenance=json.loads((R/'build/native-torpedo-probe/capture.json').read_text())
(O/'native-torpedo-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,fixture='Initial X/health controlled; all subsequent movement and guard through real inputs, no forced offscreen target',provenance=provenance,cases=cases),indent=2));(O/'native-torpedo-working.json').unlink(missing_ok=True)
