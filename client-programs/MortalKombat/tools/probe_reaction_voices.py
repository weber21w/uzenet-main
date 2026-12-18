"""Real P2 attacks against each actual selected P1 fighter, three-button mode."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
from capture_mechanics import FIGHTERS
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
for name in FIGHTERS:
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
  def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
  for mode in ('punch','kick','upper','sweep'):
   assert core.retro_unserialize(state,len(state))
   for port in (0,1):core.retro_set_controller_port_device(port,1)
   for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,482 if mode in ('upper','sweep') else 506),(0xcc4a,0)):put(a,v)
   trace=[]
   for t in range(140):
    keys=([5] if mode=='upper' and 10<=t<45 else [])
    if 20<=t<24:keys=([5,1] if mode=='upper' else [7,8] if mode=='sweep' else [8] if mode=='kick' else [1])
    advance([],keys)
    trace.append(dict(field=t,sound=word(0xfa32),bank=word(0xfa58),health=word(0xcab6),victim_id=word(0xcb80),action=word(0xcafc),y=word(0xcb4c)))
   damage=120-min(r['health'] for r in trace);assert damage>0,(name,mode,'no hit')
   events=[r for i,r in enumerate(trace) if i==0 or (r['sound'],r['bank'])!=(trace[i-1]['sound'],trace[i-1]['bank'])]
   cases.append(dict(fighter=name,mode=mode,damage=damage,trace=trace,events=events));print(name,mode,damage,[(r['field'],r['sound'],r['bank']>>9,r['y']) for r in events],flush=True)
 capture(end=0,start=999999,output='reaction-voices-'+name,resume=R/f'build/strikes-{name}/final.state',experiment=experiment)
(O/'reaction-voices-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,cases=cases,method='Actual selected fighters; unpatched ROM and P2 three-button controller attacks'),indent=2))
