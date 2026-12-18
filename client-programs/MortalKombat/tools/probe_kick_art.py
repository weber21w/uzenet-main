"""VDP states for Liu Kang's native flying kick, one per field."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture
R=Path(__file__).resolve().parents[1];D=R/'build/liu-kick-art';D.mkdir(exist_ok=True)
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 put=lambda a,v:C.memmove(mem+a,struct.pack('<H',v&65535),2)
 for _ in range(180):advance([])
 for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,402),(0xcb4a,0),(0xcc48,602),(0xcc4a,0)):put(a,v)
 p=[[7],[],[7,11]]
 for t in range(80):
  j=(t-12)//6;advance(p[j] if 0<=j<3 and (t-12)%6<5 else [],[5]);(D/f'{t:03}.wram').write_bytes(C.string_at(mem,65536))
  b=C.create_string_buffer(core.retro_serialize_size());core.retro_serialize(b,len(b));o=16+65536+8192+1+4+16;(D/f'{t:03}.vdp').write_bytes(b.raw[o:o+1024+65536+128+128+32])
capture(end=0,start=999999,output='liu-kick-probe',resume=R/'build/strikes-liu-kang/final.state',six_button=True,experiment=experiment)
