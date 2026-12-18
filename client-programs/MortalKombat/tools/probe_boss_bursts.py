"""Vary only native RNG state; observe Shang's unforced burst selection."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 advance([])
 state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state));baseline=state.raw
 cases=[]
 for seed in (0,1,0x12345678,0x80000000,0xdeadbeef,0xffffffff,0x55555555,0xaaaaaaaa):
  state=C.create_string_buffer(baseline,len(baseline));assert core.retro_unserialize(state,len(state))
  for o,v in ((0xaa98,seed>>16),(0xaa9a,seed&65535)):C.memmove(mem+o,struct.pack('<H',v),2)
  trace=[]
  for t in range(210):
   for o,v in ((0xcab6,120),(0xcb4c,0)):C.memmove(mem+o,struct.pack('<H',v),2)
   advance([]);w=struct.unpack('<32768H',C.string_at(mem,65536))
   trace.append([w[o//2] for o in (0xcbfc,0xcbc4,0xcd9a,0xcbf6,0xcbc2)])
  end=next(t for t in range(1,len(trace)) if trace[t][0]!=0x108)
  releases=[t for t in range(end) if trace[t][2]==3 and (not t or trace[t-1][2]!=3)]
  cases.append(dict(seed=seed,count=max(r[1] for r in trace[:end]),fields=end,releases=releases,trace=trace))
  print(seed,cases[-1]['count'],end,releases,flush=True)
 assert {c['count'] for c in cases}=={2,3,4}
 for c in cases:assert c['releases']==[24+41*n for n in range(c['count'])] and c['fields']==24+41*c['count'],c
 (O/'boss-bursts-reference.json').write_text(json.dumps(dict(rom_sha256=EXPECTED,method='Restore cast-start state, vary RNG seed AA98 only, leave boss process unforced; target out of projectile band',columns=['move','remaining_shots','object_lifecycle','pose','burst_wait'],cases=cases),indent=2))
capture(end=0,start=999999,output='boss-bursts-probe',resume=R/'build/shang-cast-timing/initial.state',experiment=experiment)
