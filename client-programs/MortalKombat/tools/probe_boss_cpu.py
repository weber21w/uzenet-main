"""Observe the native boss CPU: only RNG seed, opponent position, pad and health refill vary."""
import ctypes as C,json,struct,sys
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
COLS='move,pose,x,y,pending,hp,target_move,target_x,target_y,target_pose,target_hp,camera,difficulty'.split(',')
OFF=(0xcbfc,0xcbf6,0xcc48,0xcc4c,0xcbb8,0xcbb6,0xcafc,0xcb48,0xcb4c,0xcaf6,0xcab6,0xab9a,0xaabc)
def run(name,state,modes,seeds,fields,starts):
 cases=[]
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  put=lambda a,v:C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for mode in modes:
   for start in starts:
    for seed in seeds:
     s=C.create_string_buffer(saved,len(saved));assert core.retro_unserialize(s,len(s))
     put(0xaa98,seed>>16);put(0xaa9a,seed)
     trace=[]
     for t in range(fields):
      put(0xcbb6,120)
      if t%60==0:put(0xcab6,120)
      if t==0 and start:put(0xcb48,struct.unpack('<H',C.string_at(mem+0xcc48,2))[0]-start);put(0xcb4a,0)
      # libretro pad: 3 start, 4 up, 5 down, 6 left, 7 right, 0 B, 1 Y(A), 8 A(C)
      advance({'idle':[],'block':[3],'duck':[5],'punch':[1] if t%24<3 else []}[mode])
      w=struct.unpack('<32768H',C.string_at(mem,65536));trace.append([w[a//2] for a in OFF])
     cases.append(dict(mode=mode,start=start,seed=seed,trace=trace));print(name,mode,start,seed,flush=True)
 capture(end=0,start=999999,output='boss-cpu-study-'+name,resume=state,experiment=experiment)
 (O/f'native-boss-cpu-{name}.json').write_text(json.dumps(dict(source_sha256=EXPECTED,columns=COLS,cases=cases)))
if __name__=='__main__':
 seeds=[0,1,0x12345678,0x80000000,0xdeadbeef,0x55555555,0x0badf00d,0x31415926]
 for n in sys.argv[1:] or ('goro','shang'):run(n,R/f'build/{n}-native/final.state',('idle','block','duck','punch'),seeds,1200,(0,60,200))
