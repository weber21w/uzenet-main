"""Capture the source ring command: HP, then Back + punch within 24 ticks."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture
R=Path(__file__).resolve().parents[1];O=R/'build/actors';results=[]
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 for _ in range(180):advance([])
 baseline=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(baseline,len(baseline))
 for mode in ('hit','miss','block','chip-ko'):
  assert core.retro_unserialize(baseline,len(baseline));core.retro_set_controller_port_device(0,device)
  for o,v in [(0xcab6,120),(0xcbb6,1 if mode=='chip-ko' else 120),(0xcb48,442),(0xcb4a,0),(0xcc48,642),(0xcc4a,0),(0xcc4c,0 if mode=='miss' else 104)]:C.memmove(mem+o,struct.pack('<H',v),2)
  folder=R/f'build/ring-{mode}';folder.mkdir(exist_ok=True);trace=[]
  for t in range(180):
   advance([10] if 12<=t<14 else [6] if 16<=t<20 else [6,1] if 20<=t<23 else [],[0] if mode in ('block','chip-ko') else [])
   raw=C.string_at(mem,65536);(folder/f'{t:03}.wram').write_bytes(raw);w=struct.unpack('<32768H',raw)
   trace.append([w[o//2] for o in (0xcab4,0xcaf6,0xcbb4,0xcbb6,0xcb48,0xcb4a,0xcd40,0xcd42,0xcd48,0xcd4a,0xcd4c)])
   state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state));off=16+65536+8192+1+4+16;(folder/f'{t:03}.vdp').write_bytes(state.raw[off:off+1024+65536+128+128+32])
  result=dict(mode=mode,command=[[10],[],[6],[6,1]],start=20,trace=trace,damage=(1 if mode=='chip-ko' else 120)-min(r[3] for r in trace));results.append(result)
  release=next(t for t,r in enumerate(trace) if r[6]);ready=next((t for t in range(21,180) if trace[t][0]==0xb7ac),None)
  print(mode,'release',release-20,'ready',ready-20 if ready is not None else None,'velocity',trace[release][6:8],'damage',result['damage'],flush=True)
capture(end=0,start=999999,output='ring-probe',resume=R/'build/strikes-sonya/final.state',six_button=True,experiment=experiment)
(O/'ring-reference.json').write_text(json.dumps(results,indent=2))
