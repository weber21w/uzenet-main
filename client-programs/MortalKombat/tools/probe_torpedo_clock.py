"""Observe torpedo process clocks across input phases, facings and health."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';names=json.loads((O/'assets.json').read_text())['fighters'];cases=[];provenance=[]
for f,name in enumerate(names):
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  word=lambda a:int.from_bytes(C.string_at(mem+(a&65535),2),'little')
  def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(120):advance([])
  assert word(0xcb80)==[0,1,5,6,2,3,4][f] and word(0xcc80)==2
  base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
  for root in ((482,582,682) if f==2 else (582,)):
   for face in (0,1):
    for phase in range(4):
     for hp in (1,12,120):
      assert core.retro_unserialize(base,len(base))
      for port in (0,1):core.retro_set_controller_port_device(port,device)
      for a,v in ((0xcab6,hp),(0xcbb6,120),(0xcb48,root-140 if face else root),(0xcb4a,0),(0xcc48,root if face else root-140),(0xcc4a,0)):put(a,v)
      trace=[];start=12+phase
      for t in range(165):
       j=(t-start)//6;pattern=[[7 if face else 6],[],[7 if face else 6],[6 if face else 7]];keys=pattern[j] if 0<=j<len(pattern) and (t-start)%6<5 else []
       advance([],keys);row=dict(field=t,hp=word(0xcab6),counter_8882=word(0x8882),video_clock=word(0x8892),camera=word(0xab9a))
       for pre,off in (('',0),('owner_',256)):
        sp=word(0xca94+off);row[pre+'pc']=word(sp+60)*65536+word(sp+62);row[pre+'wait']=word(sp+2);row[pre+'d5']=word(sp+22);row[pre+'d7']=word(sp+30)
        for key,a in (('x',0xcb48),('xf',0xcb4a),('y',0xcb4c),('yf',0xcb4e),('vx',0xcb40),('vxf',0xcb42),('pose',0xcaf6),('flags',0xcb54)):row[pre+key]=word(a+off)
       trace.append(row)
      contact=next((t for t,q in enumerate(trace) if q['hp']<hp),None);carry=next((t for t,q in enumerate(trace) if q['owner_pc']==0xad18),None);recoil=next((t for t,q in enumerate(trace) if q['owner_pc']==0xc53c),None)
      assert contact is not None and recoil is not None,(f,root,face,phase,hp)
      cases.append(dict(fighter=f,root=root,facing=face,phase=phase,hp=hp,contact=contact,carry=carry,recoil=recoil,trace=trace))
  print(name,'captured',len(cases),flush=True)
 folder='native-torpedo-clock-'+name
 capture(end=0,start=999999,output=folder,resume=R/f'build/throw-pair-{f}-4/final.state',six_button=True,experiment=experiment)
 provenance.append(json.loads((R/'build'/folder/'capture.json').read_text()))
(O/'native-torpedo-clock-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,scope='Unpatched ROM, legal roster, controlled initial roots/HP, real P2 torpedo inputs; saved process registers observed without alteration',provenance=provenance,cases=cases),indent=2))
