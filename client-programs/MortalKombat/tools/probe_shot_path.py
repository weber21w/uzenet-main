"""Native projectile root per field (object at CD00) with every contact outcome."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
from capture_mechanics import FIGHTERS,PROJECTILES
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
COLS=['move','pose','x','y','hp','target_move','target_pose','target_x','target_y','camera','shot_vx','shot_x','shot_xf','shot_y','shot_pose']
OFF=(0xcafc,0xcaf6,0xcb48,0xcb4c,0xcbb6,0xcbfc,0xcbf6,0xcc48,0xcc4c,0xab9a,0xcd40,0xcd48,0xcd4a,0xcd4c,0xccf6)
for f,name in enumerate(FIGHTERS):
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  put=lambda a,v:C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
  for gap,state in ((200,'duck'),(60,'stand'),(80,'stand'),(120,'stand'),(160,'stand'),(200,'stand'),(60,'block'),(120,'block'),(200,'block')):
   assert core.retro_unserialize(base,len(base))
   for port in (0,1):core.retro_set_controller_port_device(port,device)
   for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,442+gap),(0xcc4a,0)):put(a,v)
   p=PROJECTILES[f];start=12;last=start+(len(p)-1)*6;tr=[]
   if f==3:last=start+8
   for t in range(160):
    local=t-start;j=local//6;keys=p[j] if 0<=j<len(p) and local%6<5 else []
    if f==1 and start-6<=t<last+12:keys=list(set(keys+[0]))
    if f==3:keys=[10] if 0<=local<2 else [6] if 4<=local<8 else [6,1] if 8<=local<11 else []
    advance(keys,[0] if state=='block' else [5] if state=='duck' else []);w=struct.unpack('<32768H',C.string_at(mem,65536));tr.append([w[a//2] for a in OFF])
   cases.append(dict(fighter=f,gap=gap,state=state,last=last,trace=tr))
 capture(end=0,start=999999,output='shot-path-'+name,resume=R/f'build/strikes-{name}/final.state',six_button=True,experiment=experiment)
(O/'native-shot-path.json').write_text(json.dumps(dict(source_sha256=EXPECTED,columns=COLS,cases=cases)))
