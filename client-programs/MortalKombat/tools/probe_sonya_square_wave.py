"""Test physical Sonya square-wave commands against the unpatched source ROM."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]

def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;memory=core.retro_get_memory_data(2)
 word=lambda a:int.from_bytes(C.string_at(memory+a,2),'little')
 def put(a,v):C.memmove(memory+a,struct.pack('<H',v&65535),2)
 for _ in range(180):advance([])
 base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
 for name,pattern in (('forward-back-lp',[[7],[6,1]]),('forward-back-hp',[[7],[6,10]]),('back-forward-hp',[[6],[7,10]]),('forward-back-hk',[[7],[6,11]]),('back-forward-lp',[[6],[7,1]])):
  assert core.retro_unserialize(base,len(base));core.retro_set_controller_port_device(0,device)
  for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,582),(0xcc4a,0)):put(a,v)
  trace=[]
  for t in range(210):
   j=(t-12)//6;keys=pattern[j] if 0<=j<len(pattern) and (t-12)%6<5 else [];advance(keys)
   trace.append(dict(field=t,action=word(0xcafc),dispatch=word(0xcab4),pose=word(0xcaf6),health=word(0xcbb6),x=word(0xcb48),xf=word(0xcb4a),y=word(0xcb4c),yf=word(0xcb4e),vx=word(0xcb40),vxf=word(0xcb42)))
  c=dict(command=name,pattern=pattern,damage=120-min(q['health'] for q in trace),actions=sorted(set(q['action'] for q in trace)),trace=trace);cases.append(c);print(name,'damage',c['damage'],'actions',c['actions'],flush=True)

capture(end=0,start=999999,output='native-sonya-square-wave-probe',resume=R/'build/strikes-sonya/final.state',six_button=True,experiment=experiment)
provenance=json.loads((R/'build/native-sonya-square-wave-probe/capture.json').read_text());(O/'native-sonya-square-wave-command-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,provenance=provenance,cases=cases),indent=2))
