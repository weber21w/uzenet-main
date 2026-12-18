"""Capture the recovered enhanced-ROM slide command, on hit and on miss."""
import ctypes as C,json,struct,sys
from pathlib import Path
from capture_reference import capture
R=Path(__file__).resolve().parents[1];O=R/'build/actors';results=[];initial=1 if '--lethal' in sys.argv else 120
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 for _ in range(180):advance([])
 baseline=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(baseline,len(baseline))
 for gap in (80,200):
  assert core.retro_unserialize(baseline,len(baseline));core.retro_set_controller_port_device(0,device)
  for o,v in [(0xcab6,120),(0xcbb6,initial),(0xcb48,442),(0xcb4a,0),(0xcc48,442+gap),(0xcc4a,0),(0xcc4c,0 if gap==400 else 104)]:C.memmove(mem+o,struct.pack('<H',v),2)
  folder=R/f'build/slide-block-{gap}-{initial}';folder.mkdir(exist_ok=True);trace=[]
  for t in range(160):
   advance([6,8,11] if 12<=t<17 else [],[5,0])
   raw=C.string_at(mem,65536);(folder/f'{t:03}.wram').write_bytes(raw)
   w=struct.unpack('<32768H',raw);trace.append([w[o//2] for o in (0xcab4,0xcaf6,0xcbb4,0xcbb6,0xcb40,0xcb42,0xcb48,0xcb4a,0xcc48,0xcc4a)])
   state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state));off=16+65536+8192+1+4+16;(folder/f'{t:03}.vdp').write_bytes(state.raw[off:off+1024+65536+128+128+32])
  results.append(dict(gap=gap,command=[6,8,11],trace=trace,initial_health=initial,damage=initial-min(r[3] for r in trace)))
capture(end=0,start=999999,output='slide-block-probe',resume=R/'build/strikes-sub-zero/final.state',resume_frame=4500,six_button=True,experiment=experiment)
(O/('slide-block-lethal-reference.json' if initial==1 else 'slide-block-reference.json')).write_text(json.dumps(results,indent=2))
for r in results:
 tr=r['trace'];print(r['gap'],r['damage'],'ready',next((t-12 for t in range(13,160) if tr[t][0]==0xb7ac),None),'velocity fields',[t-12 for t in range(12,160) if tr[t][4]])

