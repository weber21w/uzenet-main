"""Trace both FM interfaces and native PCM requests for controlled contacts."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
from capture_mechanics import FIGHTERS
R=Path(__file__).resolve().parents[1];O=R/'build/actors';rom=next((R/'assets').glob('*.md')).read_bytes();cases=[]
logger=bytes.fromhex('40e748e7408041f9fffff90032100241001e3180100254504cdf010246df')
stub0=logger+rom[0x1fad24:0x1fad2c]+bytes.fromhex('4ef9001fad2c')
stub1=logger+bytes.fromhex('4eb9001faeac66064ef9001fad624ef9001fad66')
patches=[dict(offset=0x1fad24,expected=rom[0x1fad24:0x1fad2c].hex(),replacement='4ef9003ff0004e71'),dict(offset=0x1fad5c,expected='6100014e6604',replacement='4ef9003ff060'),dict(offset=0x3ff000,expected='00'*len(stub0),replacement=stub0.hex()),dict(offset=0x3ff060,expected='00'*len(stub1),replacement=stub1.hex())]
for name in FIGHTERS:
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
  def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
  for mode in ('hp-miss','hp-hit','hp-block','hk-miss','hk-hit','hk-block'):
   assert core.retro_unserialize(state,len(state))
   for port in (0,1):core.retro_set_controller_port_device(port,device)
   for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,642 if mode.endswith('miss') else 498),(0xcc4a,0)):put(a,v)
   trace=[]
   for t in range(100):
    put(0xf900,0);advance([10 if mode.startswith('hp') else 11] if 12<=t<16 else [],[0] if mode.endswith('block') else [])
    count=word(0xf900);assert count<=32
    trace.append(dict(field=t,health=word(0xcbb6),fm=[word(0xf902+i) for i in range(0,count,2)],pcm=word(0xfa32),bank=word(0xfa58),victim_action=word(0xcbfc),pose=word(0xcaf6),victim_pose=word(0xcbf6)))
   c=dict(fighter=name,mode=mode,trace=trace);cases.append(c)
   print(name,mode,[(r['field'],r['fm'],r['pcm'],r['health']) for r in trace if r['fm']],flush=True)
 capture(end=0,start=999999,output='contact-sound-'+name,resume=R/f'build/strikes-{name}/final.state',six_button=True,experiment=experiment,rom_patches=patches)
(O/'contact-sound-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,rom_patches=patches,cases=cases,method='FM entry logging, both priority paths; field timing is observational'),indent=2))
