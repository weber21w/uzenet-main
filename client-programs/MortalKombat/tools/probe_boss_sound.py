"""Observe native boss casts and held-block contacts, including PCM requests."""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
rom=next((R/'assets').glob('*.md')).read_bytes()
stub=bytes.fromhex('33f9fffff900fffff90433c3fffff9005279fffff902')+rom[0x281c20:0x281c26]+bytes.fromhex('4ef900281c26')
patches=[dict(offset=0x281c20,expected='78003203e741',replacement='4ef9003ff000'),dict(offset=0x3ff000,expected='00'*len(stub),replacement=stub.hex())]
for name in ('goro','shang'):
 for logged in (False,True):
  def experiment(core,advance,saved,device):
   core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
   def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
   def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
   state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
   for mode in ('miss','block','hit'):
    assert core.retro_unserialize(state,len(state))
    for port in (0,1):core.retro_set_controller_port_device(port,device)
    trace=[];cast_start=None
    for t in range(180):
     put(0xcab6,120)
     if cast_start is None or mode=='miss':put(0xcb4c,0)
     if cast_start is not None and t==cast_start+1:
      put(0xcb48,word(0xcc48)-140);put(0xcb4a,0)
      if mode!='miss':put(0xcb4c,104)
     if logged:put(0xf902,0)
     advance([0] if mode=='block' and cast_start is not None else [])
     row={k:word(a) for k,a in [('boss_move',0xcbfc),('boss_pose',0xcbf6),('target_action',0xcafc),('boss_dispatch',0xcbb4),('health',0xcab6),('sound',0xfa32),('bank',0xfa58),('shot_vx',0xce40),('shot_x',0xce48),('boss_x',0xcc48),('target_x',0xcb48),('target_y',0xcb4c)]};row['field']=t
     if cast_start is None and (row['boss_pose']==0x22d8 if name=='goro' else row['boss_move']==0x108):cast_start=t
     if logged:row.update(count=word(0xf902),request=word(0xf900),previous=word(0xf904))
     trace.append(row)
    assert cast_start is not None,(name,mode,'no unforced cast')
    case=dict(boss=name,mode=mode,logged=logged,cast_start=cast_start,trace=trace);cases.append(case)
    print(name,mode,logged,cast_start,[(r['field'],r.get('request',r['sound']),hex(r['boss_move']),r['shot_vx']) for i,r in enumerate(trace) if r.get('count',False) or not logged and (i==0 or r['sound']!=trace[i-1]['sound'])],flush=True)
  capture(end=0,start=999999,output='boss-sound-'+name+('-logged' if logged else ''),resume=R/f'build/{name}-cast-timing/initial.state',six_button=True,experiment=experiment,rom_patches=patches if logged else None)
for c in [c for c in cases if c['logged']]:
 original=next(a for a in cases if not a['logged'] and (a['boss'],a['mode'])==(c['boss'],c['mode']))
 assert all({k:r[k] for k in s}==s for r,s in zip(c['trace'],original['trace'])),(c['boss'],c['mode'],'logger changed state')
(O/'boss-sound-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,cases=cases,rom_patches=patches,observed_fields_match=True),indent=2))
