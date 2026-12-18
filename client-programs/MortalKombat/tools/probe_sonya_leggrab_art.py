"""Capture Sonya's native leg grab against all seven victims, with VDP state."""
import ctypes as C,hashlib,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
# Player one is selected with the native fighter ids used by capture_throw_victims.
ids=[0,1,5,6,2,3,4]
def run(victim):
 folder=f'native-sonya-leggrab-art-{victim}'
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
  def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(240):advance([])
  assert (word(0xcb80),word(0xcc80))==(6,ids[victim]),(word(0xcb80),word(0xcc80))
  base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
  for gap,save in ((40,False),(80,True)):
   assert core.retro_unserialize(base,len(base))
   for port in (0,1):core.retro_set_controller_port_device(port,device)
   for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,442+gap),(0xcc4a,0)):put(a,v)
   trace=[];frames=[];dest=R/'build'/folder
   for field in range(160):
    image=advance([5,10,8] if 12<=field<15 else [],[])
    if save and field>=22:
     raw=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(raw,len(raw))
     off=16+65536+8192+1+4+16;vdp=raw.raw[off:off+66848]
     (dest/f'{field:06}.vdp').write_bytes(vdp);(dest/f'{field:06}.wram').write_bytes(raw.raw[16:65552])
     if image is not None:image.save(dest/f'{field:06}.png')
     frames.append(dict(field=field,vdp_sha256=hashlib.sha256(vdp).hexdigest()))
    trace.append(dict(field=field,hp=word(0xcbb6),pending=word(0xcbb8),action=word(0xcafc),dispatch=word(0xcab4),pose=word(0xcaf6),
                      x=word(0xcb48),xf=word(0xcb4a),y=word(0xcb4c),yf=word(0xcb4e),camera=word(0xab9a),camera_y=word(0xab9e),
                      target_action=word(0xcbfc),target_dispatch=word(0xcbb4),target_x=word(0xcc48),target_xf=word(0xcc4a),target_y=word(0xcc4c),target_yf=word(0xcc4e),target_pose=word(0xcbf6)))
   active=next((q['field'] for q in trace if q['action']==0x117),None);assert active is not None,(victim,gap)
   contact=next((q['field'] for q in trace if q['pending'] or q['hp']<120),None)
   ready=next((t for t in range(active+1,157) if all(q['dispatch']==0xb7ac for q in trace[t:t+3])),None)
   victim_ready=next((t for t in range((contact or 150)+1,157) if all(q['target_dispatch']==0xb7ac for q in trace[t:t+3])),None)
   grab=next((t for t in range(active,157) if trace[t]['pose']==0xc30),None)
   cases.append(dict(victim=victim,gap=gap,folder=folder if save else None,active=active,grab=grab,contact=contact,ready=ready,victim_ready=victim_ready,damage=120-min(q['hp'] for q in trace),frames=frames,trace=trace))
   print(victim,gap,'active',active,'grab',grab,'contact',contact,'damage',cases[-1]['damage'],'ready',ready,'victim',victim_ready,flush=True)
 capture(end=0,start=0,every=1,output=folder,resume=R/f'build/throw-pair-3-{victim}/final.state',six_button=True,experiment=experiment)
for victim in range(7):run(victim)
(O/'native-sonya-leggrab-art-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,method=__doc__,
 provenance=[json.loads((R/f'build/native-sonya-leggrab-art-{v}/capture.json').read_text()) for v in range(7)],cases=cases),indent=2))
