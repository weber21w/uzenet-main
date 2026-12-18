"""Capture source proximity attacks at exact input-relative field timing."""
import ctypes as C,json,struct,sys
from pathlib import Path
from capture_reference import capture
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
F=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
f=sys.argv[1];out=R/('build/close-'+f);out.mkdir(exist_ok=True);results=[]
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
 mem=core.retro_get_memory_data(2)
 def w(o,v):C.memmove(mem+o,struct.pack('<H',v&65535),2)
 def r(o):return int.from_bytes(C.string_at(mem+o,2),'little')
 def save():
  b=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(b,len(b));return b.raw
 for _ in range(180):advance([])
 baseline=save()
 def trial(key,d,record=False):
  b=C.create_string_buffer(baseline,len(baseline));assert core.retro_unserialize(b,len(baseline));core.retro_set_controller_port_device(0,device)
  for o,v in [(0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,442+d),(0xcc4a,0)]:w(o,v)
  trace=[]
  for t in range(100):
   advance([key] if 12<=t<16 else [])
   trace.append([r(0xcab4),r(0xcaf6),r(0xcbb4),r(0xcbb6),r(0xcb48),r(0xcc48)])
   if record and t>=12:
    s=save();off=16+65536+8192+1+4+16
    (out/f'{key}-{t-12:03}.vdp').write_bytes(s[off:off+1024+65536+128+128+32]);(out/f'{key}-{t-12:03}.wram').write_bytes(s[16:65552])
  return trace
 for key in [10,1,11,8]:
  close=trial(key,40,True);signature=close[16][1];lo=40;hi=64
  while hi-lo>1:
   mid=(lo+hi)//2
   if trial(key,mid)[16][1]==signature:lo=mid
   else:hi=mid
  active=next(i for i,row in enumerate(close[12:]) if row[0]==0xb770)
  recovery=next(i for i,row in enumerate(close[12:]) if i>active and row[0] in (0xb7ac,0xb798))
  contact=next((i for i,row in enumerate(close[12:]) if row[2]!=close[11][2]),None)
  result=dict(key=key,threshold=lo,damage=120-min(row[3] for row in close),contact=contact,recovery=recovery,trace=close[12:]);results.append(result)
  print(f,key,lo,result['damage'],contact,recovery,flush=True)
 capture_dummy=0
capture(end=0,start=999999,output='close-probe-'+f,resume=R/f'build/strikes-{f}/final.state',resume_frame=4500,six_button=True,experiment=experiment)
(O/f'close-probe-{f}.json').write_text(json.dumps(results,indent=2))
