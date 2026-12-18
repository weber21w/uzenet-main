"""Separate boss projectile recovery from hit effects using a controlled miss."""
import ctypes as C,json,struct,sys,subprocess,concurrent.futures
from pathlib import Path
from capture_reference import capture
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
O.mkdir(parents=True,exist_ok=True)
def run(name,frame):
 folder=R/f'build/{name}-cast-timing';folder.mkdir(exist_ok=True)
 if not (folder/'initial.state').exists():
  source=json.loads((R/f'build/{name}-native/capture.json').read_text())
  capture(start=frame,end=frame+1,output=folder.name,inputs=source['inputs'],patches=source['patches'],vdp=True)
  (folder/'initial.state').write_bytes((folder/'final.state').read_bytes())
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2);trace=[]
  for t in range(180):
   # Keep only the target outside the projectile band; never force boss action.
   for o,v in [(0xcab6,120),(0xcb4c,0)]:C.memmove(mem+o,struct.pack('<H',v),2)
   advance([]);raw=C.string_at(mem,65536);w=struct.unpack('<32768H',raw)
   trace.append([w[o//2] for o in (0xcc80,0xcbfc,0xcbb4,0xcbf6,0xcab6,0xce40,0xce42,0xce48,0xce4a,0xce4c,0xcd9a)])
   (folder/f'{t:03}.wram').write_bytes(raw)
   state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
   offset=16+65536+8192+1+4+16
   (folder/f'{t:06}.vdp').write_bytes(state.raw[offset:offset+1024+65536+128+128+32])
   (folder/f'{t:06}.wram').write_bytes(raw)
  (O/f'{name}-cast-miss-reference.json').write_text(json.dumps(dict(start=frame+1,columns=['fighter','move','action','pose','target_health','shot_vx','shot_fraction','shot_x','shot_x_fraction','shot_y','shot_owner'],trace=trace),indent=2))
  print(name,[(t,r[:6]) for t,r in enumerate(trace) if t==0 or r[1]!=trace[t-1][1] or r[5]!=trace[t-1][5]],flush=True)
 capture(end=0,start=999999,output=folder.name,resume=folder/'initial.state',experiment=experiment)
if __name__=='__main__':
 if len(sys.argv)>1:run(sys.argv[1],int(sys.argv[2]))
 else:
  with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:list(pool.map(lambda j:subprocess.run([sys.executable,__file__,j[0],str(j[1])],check=True),[('goro',3603),('shang',2506)]))
