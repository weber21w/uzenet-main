"""One-field source traces for paired throws, specials and post-hit recovery."""
import ctypes as C,json,struct,sys
from pathlib import Path
from capture_reference import capture
from capture_mechanics import FIGHTERS,PROJECTILES,RUSHES
R=Path(__file__).resolve().parents[1];O=R/'build/actors';f=FIGHTERS.index(sys.argv[1]);name=FIGHTERS[f];results={};far='--far' in sys.argv
RUSHES[5]=[[7],[],[7,11]]
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 def w(o,v):C.memmove(mem+o,struct.pack('<H',v&65535),2)
 def save():
  b=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(b,len(b));return b.raw
 for _ in range(180):advance([])
 baseline=save()
 for action in (['shot','rush'] if far else ['throw','shot','rush']):
  out=R/(f'build/dynamics-{name}-{action}'+('-far' if far else ''));out.mkdir(exist_ok=True)
  b=C.create_string_buffer(baseline,len(baseline));assert core.retro_unserialize(b,len(baseline));core.retro_set_controller_port_device(0,device)
  for o,v in [(0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,482 if action=='throw' else 742 if far else 582),(0xcc4a,0)]:w(o,v)
  pattern=[[11]] if action=='throw' else PROJECTILES[f] if action=='shot' else RUSHES[f]
  trace=[]
  for t in range(180 if far else 400):
   j=(t-12)//6;keys=pattern[j] if 0<=j<len(pattern) and (t-12)%6<5 else []
   if f==1 and action!='throw' and 6<=t<18+len(pattern)*6:keys=list(set(keys+[0]))
   advance(keys);ram=C.string_at(mem,65536);words=struct.unpack('<32768H',ram)
   trace.append([words[o//2] for o in [0xcab4,0xcaf6,0xcbb4,0xcbf6,0xcbb6,0xcb48,0xcb4a,0xcb4c,0xcb4e,0xcc48,0xcc4a,0xcc4c,0xcc4e]])
   (out/f'{t:03}.wram').write_bytes(ram)
   if t<150:
    s=save();off=16+65536+8192+1+4+16;(out/f'{t:03}.vdp').write_bytes(s[off:off+1024+65536+128+128+32])
  results[action]=dict(command=pattern,final_input=12+(len(pattern)-1)*6,trace=trace,damage=120-min(r[4] for r in trace))
  print(name,action,results[action]['damage'],flush=True)
capture(end=0,start=999999,output='dynamics-probe-'+name,resume=R/f'build/strikes-{name}/final.state',resume_frame=4500,six_button=True,experiment=experiment)
(O/(f'dynamics-{name}'+('-far' if far else '')+'.json')).write_text(json.dumps(results,indent=2))
