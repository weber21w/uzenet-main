"""Native victim poses, flight and process for each rush against each regular fighter."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
from capture_mechanics import FIGHTERS,RUSHES
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUSHES[5]=[[7],[],[7,11]]
if __name__=='__main__':
 cases=[]
 for f in (0,1,5,6):
  def experiment(core,advance,saved,device):
   core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
   put=lambda a,v:C.memmove(mem+a,struct.pack('<H',v&65535),2)
   for _ in range(180):advance([])
   w=struct.unpack('<32768H',C.string_at(mem,65536));print(FIGHTERS[f],'fighters',hex(w[0xcb80//2]),hex(w[0xcc80//2]))
   for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,582),(0xcc4a,0)):put(a,v)
   pattern=RUSHES[f];start=12;last=start+(len(pattern)-1)*6;tr=[]
   for t in range(220):
    local=t-start;j=local//6;keys=pattern[j] if 0<=j<len(pattern) and local%6<5 else []
    if f==1 and start-6<=t<last+12:keys=list(set(keys+[0]))
    advance(keys);w=struct.unpack('<32768H',C.string_at(mem,65536));g=lambda a:w[a//2]
    tr.append([g(0xcbfc),g(0xcbf6),g(0xcc48),g(0xcc4c),g(0xcbb6),g(0xab9a),g(0xcafc),g(0xcaf6),g(0xcb48),g(0xcb4c)])
   cases.append(dict(fighter=f,victim=w[0xcc80//2],last=last,trace=tr))
  capture(end=0,start=999999,output='rush-victim-'+FIGHTERS[f],resume=R/f'build/strikes-{FIGHTERS[f]}/final.state',six_button=True,experiment=experiment)
 (O/'native-rush-victims.json').write_text(json.dumps(dict(source_sha256=EXPECTED,cases=cases)))
