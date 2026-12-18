"""Native attacker and victim pose, root and height per field for the four
distance-covering rushes: landed, blocked and missed, plus a landed kill."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
from capture_mechanics import FIGHTERS,RUSHES
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUSHES[5]=[[7],[],[7,11]];cases=[]
COLS=['move','pose','x','y','target_hp','target_move','target_pose','target_x','target_y','camera','counter']
OFF=(0xcafc,0xcaf6,0xcb48,0xcb4c,0xcbb6,0xcbfc,0xcbf6,0xcc48,0xcc4c,0xab9a,0x8882)
for f in (0,1,5,6):
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  put=lambda a,v:C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
  for state in ('stand','block','duck','kill'):
   for gap in (40,60,80,100,120,140,160,180,200,240):
    if state=='kill' and gap not in(140,160,180):continue
    assert core.retro_unserialize(base,len(base))
    for port in (0,1):core.retro_set_controller_port_device(port,device)
    for a,v in ((0xcab6,120),(0xcbb6,5 if state=='kill' else 120),(0xcb48,402),(0xcb4a,0),(0xcc48,402+gap),(0xcc4a,0)):put(a,v)
    p=RUSHES[f];start=12;last=start+(len(p)-1)*6;tr=[]
    for t in range(last+130):
     local=t-start;j=local//6;keys=p[j] if 0<=j<len(p) and local%6<5 else []
     if f==1 and start-6<=t<last+12:keys=list(set(keys+[0]))
     advance(keys,[0] if state=='block' else [5] if state=='duck' else []);w=struct.unpack('<32768H',C.string_at(mem,65536));tr.append([w[a//2] for a in OFF])
    cases.append(dict(fighter=f,gap=gap,state=state,last=last,trace=tr))
 capture(end=0,start=999999,output='rush-poses-'+FIGHTERS[f],resume=R/f'build/strikes-{FIGHTERS[f]}/final.state',six_button=True,experiment=experiment)
(O/'native-rush-poses.json').write_text(json.dumps(dict(source_sha256=EXPECTED,columns=COLS,cases=cases)))
