"""Observe skull startup, overlap and contact without forcing boss actions."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 def word(o):return int.from_bytes(C.string_at(mem+o,2),'little')
 def write(o,v):C.memmove(mem+o,struct.pack('<H',v&65535),2)
 advance([])
 state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state));baseline=state.raw
 cases=[]
 for gap in (40,64,96,140,200):
  for mode in ('hit','block','miss'):
   state=C.create_string_buffer(baseline,len(baseline));assert core.retro_unserialize(state,len(state))
   core.retro_set_controller_port_device(0,device)
   for o,v in ((0xaa98,0),(0xaa9a,1),(0xcab6,120),(0xcb48,word(0xcc48)-gap),(0xcb4a,0),(0xcb4c,0 if mode=='miss' else 104),(0xcb4e,0)):write(o,v)
   trace=[]
   for t in range(120):
    if mode=='miss':write(0xcb4c,0)
    advance([0] if mode=='block' else [])
    objects=[]
    for p in (0xcc92,0xcd92):
     sp=word(p+2);pc=word(sp+60)*65536+word(sp+62) if sp<65472 else 0
     objects.append([word(p+8),word(p+0xae),word(p+0xb0),word(p+0xb6),word(p+0xb8),pc])
    trace.append([word(0xcab6),word(0xcbfc),word(0xcbc4),objects,word(0xcab4),word(0xcafc),word(0xcb4c),word(0x886c),word(0xcaf6),word(0xcb48),word(0xcb4a),word(0xcb40),word(0xcb42),word(0xcb4e)])
   changes=[[t,trace[t][0]] for t in range(1,len(trace)) if trace[t][0]!=trace[t-1][0]]
   cases.append(dict(gap=gap,mode=mode,health_changes=changes,trace=trace))
   print(gap,mode,changes,flush=True)
 (O/'skull-contact-reference.json').write_text(json.dumps(dict(rom_sha256=EXPECTED,columns=['target_health','boss_move','remaining_burst','objects','target_dispatch','target_move','target_y','input','target_pose','target_x','target_x_fraction','target_vx','target_vx_fraction','target_y_fraction'],object_columns=['group','vx_integer','vx_fraction','x_integer','x_fraction','return_pc'],cases=cases),indent=2))
capture(end=0,start=999999,output='skull-contact-probe',resume=R/'build/shang-cast-timing/initial.state',six_button=True,experiment=experiment)
