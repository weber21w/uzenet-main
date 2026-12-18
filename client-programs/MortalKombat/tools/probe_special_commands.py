"""Controlled six-button source command probes; do not infer moves from names."""
import ctypes as C
import itertools,json,struct,sys
from pathlib import Path
from capture_reference import capture
R=Path(__file__).resolve().parents[1];O=R/'build/actors';name=sys.argv[1];results=[]
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
 mem=core.retro_get_memory_data(2)
 def w(o,v):C.memmove(mem+o,struct.pack('<H',v&65535),2)
 def r(o):return int.from_bytes(C.string_at(mem+o,2),'little')
 for _ in range(180):advance([])
 baseline=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(baseline,len(baseline))
 patterns=[]
 for punch in (1,10):
  patterns += [[[6,punch]],[[6],[],[punch]],[[6],[7,punch]],[[5],[7,punch]],[[6],[5],[7,punch]]]
  for kick in (8,11):patterns += [[[6,0,punch,kick]],[[6,0],[6,0,punch,kick]]]
 if '--expanded' in sys.argv:
  patterns=[]
  for attack in (0,1,8,9,10,11):
   patterns += [[[6,attack]],[[6],[],[6,attack]],[[6],[7,attack]],[[5],[7,attack]],[[6],[5],[7,attack]],[[attack]]*24+[[]]]
  for block in (0,8,9):
   for punch in (1,10):
    for kick in (0,8,9,11):
     if len({block,punch,kick})==3:patterns += [[[6,block,punch,kick]],[[6,block],[6,block,punch,kick]]]
 if '--exhaustive' in sys.argv:
  patterns=[]
  for attack in (0,1,8,9,10,11):
   for ds in itertools.product((4,5,6,7),repeat=3):patterns.append([[d] for d in ds[:-1]]+[[ds[-1],attack]])
  for direction in (5,6,7):
   for mask in range(1,64):patterns.append([[direction]+[k for bit,k in enumerate((0,1,8,9,10,11)) if mask&(1<<bit)]])
 if '--hold' in sys.argv:
  patterns=[]
  for direction in ([],[6]):
   for mask in range(1,64):patterns.append([direction+[k for bit,k in enumerate((0,1,8,9,10,11)) if mask&(1<<bit)]]*30)
 for pattern in patterns:
  assert core.retro_unserialize(baseline,len(baseline));core.retro_set_controller_port_device(0,device)
  for o,v in [(0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,642),(0xcc4a,0)]:w(o,v)
  trace=[]
  for t in range(max(150,100+len(pattern)*6)):
   j=(t-12)//6;advance(pattern[j] if 0<=j<len(pattern) and ('--hold' in sys.argv or (t-12)%6<5) else [])
   trace.append([r(o) for o in (0xcab4,0xcaf6,0xcbb4,0xcbb6,0xcb40,0xcb42,0xcb48,0xcb4a,0xcd40,0xcd42,0xcd48,0xcd4a)])
  result=dict(command=pattern,damage=120-min(row[3] for row in trace),poses=sorted(set(row[1] for row in trace[12:])),velocities=sorted(set(row[4] for row in trace[12:])),shot_velocities=sorted(set(row[8] for row in trace[12:])),trace=trace)
  results.append(result);print(name,pattern,result['damage'],result['poses'],result['velocities'],result['shot_velocities'],flush=True)
capture(end=0,start=999999,output='special-command-'+name,resume=R/f'build/strikes-{name}/final.state',resume_frame=4500,six_button=True,experiment=experiment)
(O/('special-command-'+name+('-hold' if '--hold' in sys.argv else '-exhaustive' if '--exhaustive' in sys.argv else '-expanded' if '--expanded' in sys.argv else '')+'.json')).write_text(json.dumps(results,indent=2))
