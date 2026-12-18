"""Check native pending health after suspending or replacing victim recovery.

The ROM is unpatched. At a documented field, the experiment changes only the
victim's WRAM process state, preserving its current HP/pending damage. This is
a controlled intervention, not a claim of a controller-reachable combo.
"""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 word=lambda a:int.from_bytes(C.string_at(mem+(a&65535),2),'little')
 def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
 for _ in range(120):advance([])
 base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
 for hp in (12,120):
  for mode in ('control','suspend-victim','replace-victim'):
   assert core.retro_unserialize(base,len(base))
   for port in (0,1):core.retro_set_controller_port_device(port,device)
   for a,v in ((0xcab6,hp),(0xcbb6,120),(0xcb48,582),(0xcb4a,0),(0xcc48,442),(0xcc4a,0)):put(a,v)
   original_header=C.string_at(mem+0xca92,160);original_body=C.string_at(mem+0xcb32,96);sp=word(0xca94);original_stack=C.string_at(mem+sp,word(0xca98)-sp)
   rows=[];contact=None;intervention=None
   for t in range(150):
    if contact is not None and t==contact+3 and mode!='control':
     intervention=dict(field=t,hp=word(0xcab6),pending=word(0xcab8),pc=word(word(0xca94)+60)*65536+word(word(0xca94)+62))
     if mode=='suspend-victim':put(word(0xca94)+2,32767)
     else:
      health=word(0xcab6);pending=word(0xcab8);root=C.string_at(mem+0xcb48,8)
      C.memmove(mem+0xca92,original_header,len(original_header));C.memmove(mem+0xcb32,original_body,len(original_body));C.memmove(mem+sp,original_stack,len(original_stack));C.memmove(mem+0xcb48,root,len(root));put(0xcab6,health);put(0xcab8,pending)
    j=(t-12)//6;pattern=[[6],[],[6],[7]];keys=pattern[j] if 0<=j<len(pattern) and (t-12)%6<5 else [];advance([],keys)
    stack=word(0xca94);row=dict(field=t,hp=word(0xcab6),pending=word(0xcab8),pc=word(stack+60)*65536+word(stack+62),wait=word(stack+2),owner_pc=word(word(0xcb94)+60)*65536+word(word(0xcb94)+62),x=word(0xcb48),camera=word(0xab9a));rows.append(row)
    if contact is None and row['hp']<hp:contact=t
   assert contact is not None and min(q['hp'] for q in rows)==max(0,hp-23) and rows[-1]['pending']==0,(hp,mode)
   assert not intervention or intervention['pending']>0
   cases.append(dict(initial_hp=hp,mode=mode,contact=contact,intervention=intervention,trace=rows));print(hp,mode,'drained',hp-min(q['hp'] for q in rows),'pending',rows[-1]['pending'],flush=True)
capture(end=0,start=999999,output='native-torpedo-pending-intervention',resume=R/'build/throw-pair-2-4/final.state',six_button=True,experiment=experiment)
report=dict(passed=True,source_sha256=EXPECTED,scope=__doc__,provenance=json.loads((R/'build/native-torpedo-pending-intervention/capture.json').read_text()),cases=cases)
(O/'native-torpedo-pending-reference.json').write_text(json.dumps(report,indent=2))
