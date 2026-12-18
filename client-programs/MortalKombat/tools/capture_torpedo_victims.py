"""Native P2 Raiden hit carry against all seven legally selected P1 fighters."""
import ctypes as C,hashlib,json,struct,sys
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';fighters=json.loads((O/'assets.json').read_text())['fighters'];cases=[];provenance=[]
ids=[0,1,5,6,2,3,4]
partial="--partial-subzero" in sys.argv
lethal="--lethal" in sys.argv or partial
hp=12 if partial else 1 if lethal else 120
for fighter,name in enumerate(fighters):
 if partial and fighter!=2:continue
 folder='native-torpedo-victim-'+name+('-partial' if partial else '-lethal' if lethal else '')
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;memory=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(memory+a,2),'little')
  def put(a,v):C.memmove(memory+a,struct.pack('<H',v&65535),2)
  for _ in range(120):advance([])
  assert word(0xcb80)==ids[fighter] and word(0xcc80)==2
  base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
  for facing in (0,1):
   for phase in (range(1) if lethal else range(3)):
    assert core.retro_unserialize(base,len(base))
    for port in (0,1):core.retro_set_controller_port_device(port,device)
    for a,v in ((0xcab6,hp),(0xcbb6,120),(0xcb48,442 if facing else 582),(0xcb4a,0),(0xcc48,582 if facing else 442),(0xcc4a,0)):put(a,v)
    start=12+phase;trace=[];snapshots={};canonical=not facing and not phase
    for t in range(220):
     j=(t-start)//6;pattern=[[7 if facing else 6],[],[7 if facing else 6],[6 if facing else 7]];keys=pattern[j] if 0<=j<len(pattern) and (t-start)%6<5 else [];advance([],keys)
     sp=word(0xca94);asp=word(0xcb94)
     row=dict(field=t,health=word(0xcab6),attacker_health=word(0xcbb6),action=word(0xcafc),dispatch=word(0xcab4),pose=word(0xcaf6),floor_y=word(0xcafe),return_pc=word(sp+60)*65536+word(sp+62),wait=word(sp+2),camera=word(0xab9a),camera_y=word(0xab9e),flags=word(0xcb54),attacker_action=word(0xcbfc),attacker_dispatch=word(0xcbb4),attacker_pose=word(0xcbf6),attacker_floor=word(0xcbfe),attacker_pc=word(asp+60)*65536+word(asp+62),attacker_wait=word(asp+2),attacker_flags=word(0xcc54))
     for prefix,offset in (('',0),('attacker_',256)):
      for key,a in (('x',0xcb48),('xf',0xcb4a),('y',0xcb4c),('yf',0xcb4e),('vx',0xcb40),('vxf',0xcb42),('vy',0xcb44),('vyf',0xcb46)):row[prefix+key]=word(a+offset)
     trace.append(row)
     if canonical and t>=start+16:
      state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state));snapshots[t]=state.raw
    active=next(t for t,row in enumerate(trace) if row['attacker_action']==0x112);contact=next(t for t,row in enumerate(trace) if row['health']<(hp));damage=(hp)-min(row['health'] for row in trace)
    assert damage==min(hp,23) and all(row['attacker_health']==120 for row in trace),(name,facing,phase,damage)
    carry=next((t for t in range(active,len(trace)) if trace[t]['attacker_pc']==0xad18),None);recoil=next(t for t in range(active,len(trace)) if trace[t]['attacker_pc']==0xc53c);assert lethal or carry is not None
    ready=None if lethal else next(t for t in range(contact+1,len(trace)-2) if all(row['action']==0x303 and row['dispatch']==0xb7ac for row in trace[t:t+3]));terminal=next((t for t in range(contact+1,len(trace)) if trace[t]['return_pc']==0x8432),None) if lethal else None;attacker_ready=next(t for t in range(recoil+1,len(trace)) if trace[t]['attacker_action']!=0x112);frames=[]
    if canonical:
     dest=R/'build'/folder;dest.mkdir(exist_ok=True);offset=16+65536+8192+1+4+16
     for t in range(contact-1,max(ready or (terminal+8 if terminal else contact+120),attacker_ready)+3):
      raw=snapshots[t];vdp=raw[offset:offset+66848];(dest/f'{t:06}.wram').write_bytes(raw[16:65552]);(dest/f'{t:06}.vdp').write_bytes(vdp);frames.append(dict(field=t,vdp_sha256=hashlib.sha256(vdp).hexdigest()))
    cases.append(dict(fighter=name,attacker_facing=facing,phase=phase,active=active,contact=contact,carry=carry,recoil=recoil,ready=ready,attacker_ready=attacker_ready,damage=damage,lethal=lethal,terminal=terminal,folder=folder if canonical else None,trace=trace,frames=frames));print(name,facing,phase,'carry',recoil-(carry or recoil),'victim recovery',(ready or terminal or 0)-contact,'attacker recovery',attacker_ready-contact,flush=True)
 capture(end=0,start=999999,output=folder,resume=R/f'build/throw-pair-{fighter}-4/final.state',six_button=True,experiment=experiment)
 provenance.append(json.loads((R/'build'/folder/'capture.json').read_text()))
(O/('native-torpedo-victim-partial-reference.json' if partial else 'native-torpedo-victim-lethal-reference.json' if lethal else 'native-torpedo-victim-reference.json')).write_text(json.dumps(dict(source_sha256=EXPECTED,scope='Source observations only; hit carry and victim timelines are not yet installed',fixture='Legal character-selection states; initial roots and health controlled, real P2 torpedo input, idle P1',provenance=provenance,cases=cases),indent=2))
