"""Capture what the native game displays on every field of Goro's moves.

Sprites shown at field t were placed from field t-1, so each VDP state is saved
with the previous field's work RAM. Windows come from native-boss-cpu-goro.json.
"""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];OUT=R/'build/goro-timeline';OUT.mkdir(exist_ok=True)
cases=json.loads((R/'build/actors/native-boss-cpu-goro.json').read_text())['cases']
def case(seed):return next(c for c in cases if (c['mode'],c['start'],c['seed'])==('idle',200,seed))
def begin(seed,pose,after):
 t=case(seed)['trace'];return next(i for i in range(after,len(t)) if t[i][1]==pose and t[i-1][1]!=pose)
A,B=1,0x12345678
WINDOWS=[('walk',A,begin(A,0x229c,590),46),('punch',A,begin(A,0x22d4,300),38),('kick',B,begin(B,0x232c,300),29),('leap',A,begin(A,0x22c0,600),64),
         ('lift',A,begin(A,0x2374,900),32),('hold',A,begin(A,0x2390,20),30),('throw',A,begin(A,0x2374,180),118)]
log=[]
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 put=lambda a,v:C.memmove(mem+a,struct.pack('<H',v&65535),2);off=16+65536+8192+1+4+16
 for seed in (A,B):
  s=C.create_string_buffer(saved,len(saved));assert core.retro_unserialize(s,len(s))
  put(0xaa98,seed>>16);put(0xaa9a,seed);trace=case(seed)['trace'];before=C.string_at(mem,65536)
  for t in range(1200):
   put(0xcbb6,120)
   if t%60==0:put(0xcab6,120)
   if t==0:put(0xcb48,struct.unpack('<H',C.string_at(mem+0xcc48,2))[0]-200);put(0xcb4a,0)
   advance([]);now=C.string_at(mem,65536);assert struct.unpack_from('<H',now,0xcbf6)[0]==trace[t][1],(seed,t)
   for k,(name,s2,start,n) in enumerate(WINDOWS):
    if s2==seed and start<=t<start+n:
     raw=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(raw,len(raw));f=k*1000+t-start
     (OUT/f'{f:06d}.vdp').write_bytes(raw.raw[off:off+66848]);(OUT/f'{f:06d}.wram').write_bytes(before);log.append([f,name,seed,t])
   before=now
capture(end=0,start=999999,output='goro-timeline',resume=R/'build/goro-native/final.state',experiment=experiment)
(OUT/'fields.json').write_text(json.dumps(dict(source_sha256=EXPECTED,windows=WINDOWS,fields=log)));print(len(log),WINDOWS)
