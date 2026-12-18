"""Native standing reaction of every regular fighter to every basic attack."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
from capture_mechanics import FIGHTERS
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
COLS=['move','pose','x','y','hp','camera','attacker_move','attacker_x']
OFF=(0xcafc,0xcaf6,0xcb48,0xcb4c,0xcab6,0xab9a,0xcbfc,0xcc48)
ATTACKS=dict(low_punch=([1],0),high_punch=([10],0),low_kick=([8],0),high_kick=([11],0),roundhouse=([7,11],0),crouch_kick=([5,8],10),crouch_punch=([5,1],10),crouch_high_kick=([5,11],10))
for f,name in enumerate(FIGHTERS):
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  put=lambda a,v:C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
  for attack,(keys,crouch) in ATTACKS.items():
   for gap in (44,60,76):
    for victim in ('stand','duck'):
     assert core.retro_unserialize(base,len(base))
     for port in (0,1):core.retro_set_controller_port_device(port,device)
     for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,500),(0xcb4a,0),(0xcc48,500+gap),(0xcc4a,0)):put(a,v)
     tr=[]
     for t in range(110):
      p2=keys if 14<=t<17 else [5] if crouch and 2<=t<24 else []
      advance([5] if victim=='duck' and t<60 else [],p2);w=struct.unpack('<32768H',C.string_at(mem,65536));tr.append([w[a//2] for a in OFF])
     cases.append(dict(victim=f,attack=attack,gap=gap,state=victim,trace=tr))
 capture(end=0,start=999999,output='hit-reactions-'+name,resume=R/f'build/strikes-{name}/final.state',six_button=True,experiment=experiment)
(O/'native-hit-reactions.json').write_text(json.dumps(dict(source_sha256=EXPECTED,columns=COLS,cases=cases)))
