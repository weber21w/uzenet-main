import sys,json,ctypes as C,struct
from pathlib import Path
sys.path.insert(0,'tools')
from capture_reference import capture
from capture_mechanics import PROJECTILES
R=Path(__file__).resolve().parents[1];O=R/'build/refreeze-probe';O.mkdir(exist_ok=True)
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 for _ in range(180):advance([])
 for a,v in [(0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcc48,582)]:C.memmove(mem+a,struct.pack('<H',v),2)
 rows=[]
 for t in range(330):
  local=t if t<100 else t-100;j=(local-12)//6;keys=PROJECTILES[2][j] if 0<=j<3 and (local-12)%6<5 else []
  advance(keys);ram=C.string_at(mem,65536);rows.append([t]+[struct.unpack_from('<H',ram,a)[0] for a in [0xcab4,0xcbb4,0xcab6,0xcbb6]])
  if t in [70,170,220]:
   b=C.create_string_buffer(core.retro_serialize_size());core.retro_serialize(b,len(b));off=16+65536+8192+1+4+16;(O/f'{t}.vdp').write_bytes(b.raw[off:off+1024+65536+128+128+32])
 assert rows[156][1:3]==[0xb770,0xb7ac], 'Missing double ice backfire'
 (O/'trace.json').write_text(json.dumps(rows));print([r for i,r in enumerate(rows) if i==0 or r[1:]!=rows[i-1][1:]])
capture(end=0,start=999999,output='refreeze-probe',resume=R/'build/strikes-sub-zero/final.state',six_button=True,experiment=experiment)
