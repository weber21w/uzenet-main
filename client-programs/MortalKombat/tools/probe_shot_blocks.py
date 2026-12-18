"""Controller-driven native projectile block damage, including lethal chip."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
from capture_mechanics import FIGHTERS,PROJECTILES
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
for f,name in enumerate(FIGHTERS):
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
  def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
  for phase in (0,1,2):
   for initial in (120,1):
    assert core.retro_unserialize(state,len(state))
    for port in (0,1):core.retro_set_controller_port_device(port,device)
    for a,v in ((0xcab6,120),(0xcbb6,initial),(0xcb48,442),(0xcb4a,0),(0xcc48,582),(0xcc4a,0)):put(a,v)
    trace=[]
    for t in range(150):
     local=t-12-phase;j=local//6
     keys=PROJECTILES[f][j] if 0<=j<len(PROJECTILES[f]) and local%6<5 else []
     if f==1 and 6+phase<=t<18+phase+len(PROJECTILES[f])*6:keys=list(set(keys+[0]))
     if f==3:keys=[10] if 12+phase<=t<14+phase else [6] if 16+phase<=t<20+phase else [6,1] if 20+phase<=t<23+phase else []
     advance(keys,[0])
     trace.append(dict(field=t,health=word(0xcbb6),caster=word(0xcab4),victim=word(0xcbb4),shot_vx=word(0xcd40)))
    case=dict(fighter=name,phase=phase,initial_health=initial,damage=initial-min(r['health'] for r in trace),trace=trace)
    assert any(r['shot_vx'] for r in trace),(name,phase,initial,'no projectile velocity')
    cases.append(case);print(name,phase,initial,case['damage'],flush=True)
 capture(end=0,start=999999,output='shot-block-'+name,resume=R/f'build/strikes-{name}/final.state',six_button=True,experiment=experiment)
(O/'shot-block-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,method='Fresh projectile commands against held standing Block; three input phases and full/one health',cases=cases),indent=2))
