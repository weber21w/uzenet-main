"""Native outcome of every projectile and rush against a standing, blocking,
ducking or jumping opponent at five distances: contact, damage and recoveries."""
import ctypes as C,json,struct
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from capture_reference import capture,EXPECTED
from capture_mechanics import FIGHTERS,PROJECTILES,RUSHES
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUSHES[5]=[[7],[],[7,11]]
COLS='move,dispatch,x,y,hp,target_move,target_dispatch,target_x,target_y,target_hp,shot_vx,camera'.split(',')
OFF=(0xcafc,0xcab4,0xcb48,0xcb4c,0xcab6,0xcbfc,0xcbb4,0xcc48,0xcc4c,0xcbb6,0xcd40,0xab9a)
GAPS=(60,100,140,200,260);STATES=('stand','block','duck','jump0','jump12','jump24')
def probe(f):
 cases=[];name=FIGHTERS[f]
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  put=lambda a,v:C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
  for move in ('shot','rush'):
   for gap in GAPS:
    for state in STATES:
     for phase in (0,1):
      assert core.retro_unserialize(base,len(base))
      for port in (0,1):core.retro_set_controller_port_device(port,device)
      for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,442+gap),(0xcc4a,0)):put(a,v)
      pattern=(PROJECTILES if move=='shot' else RUSHES)[f];start=12+phase;last=start+(len(pattern)-1)*6;trace=[]
      for t in range(300):
       local=t-start;j=local//6;keys=pattern[j] if 0<=j<len(pattern) and local%6<5 else []
       if f==1 and start-6<=t<last+12:keys=list(set(keys+[0]))
       if f==3 and move=='shot':keys=[10] if 0<=local<2 else [6] if 4<=local<8 else [6,1] if 8<=local<11 else []
       d=int(state[4:]) if state.startswith('jump') else 0
       other=[0] if state=='block' else [5] if state=='duck' else [4] if state.startswith('jump') and last+d<=t<last+d+3 else []
       advance(keys,other);w=struct.unpack('<32768H',C.string_at(mem,65536));trace.append([w[a//2] for a in OFF])
      cases.append(dict(fighter=f,move=move,gap=gap,state=state,phase=phase,start=start,last=last,trace=trace))
 capture(end=0,start=999999,output='special-matrix-'+name,resume=R/f'build/strikes-{name}/final.state',six_button=True,experiment=experiment);return cases
if __name__=='__main__':
 with ProcessPoolExecutor(3) as pool:cases=sum(pool.map(probe,range(7)),[])
 (O/'native-special-matrix.json').write_text(json.dumps(dict(source_sha256=EXPECTED,columns=COLS,cases=cases)));print(len(cases))
