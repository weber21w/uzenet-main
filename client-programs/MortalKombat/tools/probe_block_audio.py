"""Compare unpatched native block/miss/hit audio with matched inputs/state."""
import ctypes as C,hashlib,json,struct
from pathlib import Path
import numpy as np
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
for mode in ('miss','block','hit'):
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  for _ in range(180):advance([])
  for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,642 if mode=='miss' else 498),(0xcc4a,0)):C.memmove(mem+a,struct.pack('<H',v),2)
  trace=[]
  for t in range(125):
   advance([11] if 12<=t<16 else [],[0] if mode=='block' else [])
   trace.append(dict(field=t,health=int.from_bytes(C.string_at(mem+0xcbb6,2),'little'),sound=int.from_bytes(C.string_at(mem+0xfa32,2),'little')))
  cases.append(dict(mode=mode,trace=trace))
 capture(end=0,start=0,output='block-audio-'+mode,resume=R/'build/strikes-johnny-cage/final.state',six_button=True,experiment=experiment,audio=True)
waves={m:np.frombuffer((R/f'build/block-audio-{m}/audio.pcm').read_bytes(),'<i2').astype(int) for m in ('miss','block','hit')}
assert len({len(x) for x in waves.values()})==1
report=dict(source_sha256=EXPECTED,cases=cases,samples=len(waves['miss']),block_identical_to_miss=np.array_equal(waves['block'],waves['miss']),hit_identical_to_miss=np.array_equal(waves['hit'],waves['miss']),max_block_difference=int(abs(waves['block']-waves['miss']).max()),block_changed_samples=int(np.count_nonzero(waves['block']-waves['miss'])),pcm_sha256={m:hashlib.sha256((R/f'build/block-audio-{m}/audio.pcm').read_bytes()).hexdigest() for m in waves})
(O/'block-audio-reference.json').write_text(json.dumps(report,indent=2));print(json.dumps({k:v for k,v in report.items() if k!='cases'},indent=2))
