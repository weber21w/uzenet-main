"""Observe torpedo damage scheduling at partial health and stage boundaries."""
import ctypes as C,hashlib,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[];provenance=[]
fighters=json.loads((O/'assets.json').read_text())['fighters'];ids=[0,1,5,6,2,3,4]
for fighter,name in enumerate(fighters):
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;memory=core.retro_get_memory_data(2)
  word=lambda a:int.from_bytes(C.string_at(memory+a,2),'little')
  def put(a,v):C.memmove(memory+a,struct.pack('<H',v&65535),2)
  for _ in range(120):advance([])
  assert word(0xcb80)==ids[fighter] and word(0xcc80)==2
  base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
  trials=[(hp,582,None) for hp in (*range(1,25),120)]
  if fighter in (0,2,4):trials += [(hp,root,None) for hp in (12,120) for root in (650,700,740)]
  if fighter==0:trials += [(120,582,start) for start in range(12,37,3)]
  for hp,root,shot in trials:
   assert core.retro_unserialize(base,len(base))
   for port in (0,1):core.retro_set_controller_port_device(port,device)
   for a,v in ((0xcab6,hp),(0xcbb6,120),(0xcb48,root),(0xcb4a,0),(0xcc48,root-140),(0xcc4a,0)):put(a,v)
   trace=[]
   for t in range(200):
    j=(t-12)//6;pattern=[[6],[],[6],[7]];keys=pattern[j] if 0<=j<len(pattern) and (t-12)%6<5 else []
    pkeys=[]
    if shot is not None:
     # Cage's legal back/forward LP, while facing left.
     q=(t-shot)//4;pattern1=[[7],[6,1]];pkeys=pattern1[q] if 0<=q<2 and (t-shot)%4<3 else []
    advance(pkeys,keys);sp=word(0xca94);asp=word(0xcb94)
    row=dict(field=t,hp=word(0xcab6),owner_hp=word(0xcbb6),action=word(0xcafc),owner_action=word(0xcbfc),pose=word(0xcaf6),owner_pose=word(0xcbf6),pc=word(sp+60)*65536+word(sp+62),owner_pc=word(asp+60)*65536+word(asp+62),camera=word(0xab9a))
    for prefix,offset in (('',0),('owner_',256)):
     for k,a in (('x',0xcb48),('xf',0xcb4a),('y',0xcb4c),('yf',0xcb4e)):row[prefix+k]=word(a+offset)
    trace.append(row)
   contact=next((t for t,r in enumerate(trace) if r['hp']<hp),None)
   recoil=next((t for t,r in enumerate(trace) if r['owner_pc']==0xc53c),None)
   zero=next((t for t,r in enumerate(trace) if not r['hp']),None)
   damage=hp-min(r['hp'] for r in trace);owner_damage=120-min(r['owner_hp'] for r in trace)
   case=dict(fighter=name,initial_hp=hp,root=root,shot=shot,contact=contact,recoil=recoil,zero=zero,damage=damage,owner_damage=owner_damage,trace=trace);cases.append(case)
   print(name,hp,root,'shot',shot,'contact',contact,'recoil',recoil,'zero',zero,'damage',damage,'owner_damage',owner_damage,flush=True)
 capture(end=0,start=999999,output='native-torpedo-drain-'+name,resume=R/f'build/throw-pair-{fighter}-4/final.state',six_button=True,experiment=experiment)
 provenance.append(json.loads((R/'build'/('native-torpedo-drain-'+name)/'capture.json').read_text()))
 (O/'native-torpedo-drain-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,scope='Observations; initial health/roots controlled, real P2 torpedo and optional P1 projectile inputs, no ROM patches',provenance=provenance,cases=cases),indent=2))
