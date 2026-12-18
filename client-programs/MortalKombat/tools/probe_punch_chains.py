"""Measure repeated punch edges and capture both arms from the native reference."""
import ctypes as C,json,struct,sys
from pathlib import Path
from capture_reference import capture
R=Path(__file__).resolve().parents[1];f=sys.argv[1]
out=R/'build'/('punch-chain-'+f);out.mkdir(exist_ok=True)
results=[]
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
 mem=core.retro_get_memory_data(2)
 def w(o,v):C.memmove(mem+o,struct.pack('<H',v&65535),2)
 def r(o):return int.from_bytes(C.string_at(mem+o,2),'little')
 def save():
  b=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(b,len(b));return b.raw
 for _ in range(180):advance([])
 baseline=save()
 for key in (10,1):
  for interval in (0,4,6,8,10,12,16,20):
   b=C.create_string_buffer(baseline,len(baseline));assert core.retro_unserialize(b,len(baseline));core.retro_set_controller_port_device(0,device)
   for o,v in [(0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,642),(0xcc4a,0)]:w(o,v)
   rows=[]
   for t in range(100):
    press=t>=12 and ((t-12)%interval==0 if interval else t==12)
    advance([key] if press else [])
    rows.append([r(0xcab4),r(0xcaf6),r(0xcb48),r(0xcbb4),r(0xcc48)])
    if interval==6 and t>=12:
     s=save();a=16+65536+8192+1+4+16
     (out/f'{key}-{t-12:03}.vdp').write_bytes(s[a:a+1024+65536+128+128+32])
     (out/f'{key}-{t-12:03}.wram').write_bytes(s[16:65552])
   results.append(dict(key=key,interval=interval,trace=rows[12:]))
capture(end=0,start=999999,output='punch-chain-probe-'+f,resume=R/f'build/strikes-{f}/final.state',resume_frame=4500,six_button=True,experiment=experiment)
(out/'reference.json').write_text(json.dumps(results,indent=2))
for c in results:
 runs=[]
 for t,row in enumerate(c['trace']):
  if not runs or runs[-1][1]!=row[1]:runs.append([t,row[1]])
 print(c['key'],c['interval'],[(t,hex(v)) for t,v in runs])
