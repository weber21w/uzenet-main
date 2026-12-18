"""Measure P1 recovery from P2 diagonal kicks using native controller input."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
fighters=json.loads((O/'assets.json').read_text())['fighters'];cases=[]
for fighter in fighters:
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
  mem=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
  def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  for port in (0,1):core.retro_set_controller_port_device(port,device)
  for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,582),(0xcc4a,0)):put(a,v)
  trace=[]
  for t in range(170):
   advance([],([4,6] if t<4 else [])+([11] if 32<=t<36 else []))
   sp=word(0xcb94)
   trace.append([word(a) for a in (0xcab4,0xcaf6,0xcab6,0xcb48,0xcb4a,0xcb4c,0xcb4e,0xcc48,0xcc4a,0xcbb4,0xcbf6,0xcc4c)]+[word(sp+60)*65536+word(sp+62),word(sp+2)])
  idle=trace[0][0];contact=next(t for t,r in enumerate(trace) if r[0]!=idle)
  ready=next(t for t in range(contact+1,len(trace)-8) if all(r[0]==idle for r in trace[t:t+8]))
  case=dict(fighter=fighter,contact=contact,ready=ready,damage=120-min(r[2] for r in trace),trace=trace)
  cases.append(case);print(fighter,contact,ready,case['damage'],flush=True)
 capture(end=0,start=999999,output='jump-reaction-'+fighter,resume=R/f'build/strikes-{fighter}/final.state',six_button=True,experiment=experiment)
(O/'jump-reaction-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,columns=['action','pose','health','x','xf','y','yf','attacker_x','attacker_xf','attacker_action','attacker_pose','attacker_y','attacker_return_pc','attacker_wait_ticks'],cases=cases),indent=2))
