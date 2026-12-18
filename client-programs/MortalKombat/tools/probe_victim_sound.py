"""Diagnostic for object-ID-only changes, not selected-roster voice evidence.

Use probe_reaction_voices.py for real selected-victim reaction measurements.
"""
import ctypes as C,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';rom=next((R/'assets').glob('*.md')).read_bytes();cases=[]
stub=bytes.fromhex('33f9fffff900fffff90433c3fffff9005279fffff902')+rom[0x281c20:0x281c26]+bytes.fromhex('4ef900281c26')
patches=[dict(offset=0x281c20,expected='78003203e741',replacement='4ef9003ff000'),dict(offset=0x3ff000,expected='00'*len(stub),replacement=stub.hex())]
for logged in (False,True):
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
  def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
  for victim in range(7):
   for mode in ('hp','hk','upper'):
    assert core.retro_unserialize(state,len(state))
    for port in (0,1):core.retro_set_controller_port_device(port,device)
    for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,482 if mode=='upper' else 506),(0xcc4a,0),(0xcc80,victim)):put(a,v)
    trace=[]
    for t in range(125):
     if logged:put(0xf902,0)
     keys=([5,10] if mode=='upper' else [11 if mode=='hk' else 10]) if 12<=t<16 else []
     advance(keys)
     row=dict(field=t,sound=word(0xfa32),bank=word(0xfa58),health=word(0xcbb6),victim_action=word(0xcbfc),victim_id=word(0xcc80),victim_y=word(0xcc4c))
     if logged:row.update(count=word(0xf902),request=word(0xf900),previous=word(0xf904))
     trace.append(row)
    if min(r['health'] for r in trace)==120:(O/'victim-sound-debug.json').write_text(json.dumps(trace,indent=2))
    assert min(r['health'] for r in trace)<120,(victim,mode,'no contact')
    events=[r for i,r in enumerate(trace) if r.get('count') or not logged and (i==0 or r['sound']!=trace[i-1]['sound'])]
    cases.append(dict(victim=victim,mode=mode,logged=logged,trace=trace,events=events));print(victim,mode,logged,[(r['field'],r.get('request',r['sound']),r['bank']>>9,r['health']) for r in events],flush=True)
 capture(end=0,start=999999,output='victim-sound'+('-logged' if logged else ''),resume=R/'build/strikes-johnny-cage/final.state',six_button=True,experiment=experiment,rom_patches=patches if logged else None)
differences=[]
for c in [c for c in cases if c['logged']]:
 old=next(a for a in cases if not a['logged'] and a['victim']==c['victim'] and a['mode']==c['mode'])
 changed=[i for i,(r,s) in enumerate(zip(c['trace'],old['trace'])) if {k:r[k] for k in s}!=s]
 if changed:differences.append(dict(victim=c['victim'],mode=c['mode'],fields=changed))
(O/'victim-sound-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,cases=cases,rom_patches=patches,instrumentation_differences=differences,method='Only native object fighter ID CC80 is varied; real hit/uppercut controller input, no forced reaction'),indent=2))
