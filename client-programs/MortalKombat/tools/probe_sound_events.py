"""Observe native PCM requests during controller-driven combat events."""
import ctypes as C,json,struct,sys
from pathlib import Path
from capture_reference import capture,EXPECTED
from capture_mechanics import FIGHTERS,PROJECTILES,RUSHES
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
common='--common' in sys.argv
requests='--requests' in sys.argv or common
rom=next((R/'assets').glob('*.md')).read_bytes()
# Observe calls before native sound priority filtering. Three unused scratch
# words retain the request count and last two IDs; validate against unpatched
# captures after the run. Original displaced instructions and CCR are restored.
stub=bytes.fromhex('33f9fffff900fffff90433c3fffff9005279fffff902')+rom[0x281c20:0x281c26]+bytes.fromhex('4ef900281c26')
rom_patches=[dict(offset=0x281c20,expected='78003203e741',replacement='4ef9003ff000'),dict(offset=0x3ff000,expected='00'*len(stub),replacement=stub.hex())] if requests else None
if common:
 # Observe both native sound-table entry paths before the shared priority gate.
 # Preserve SR before logging, then reproduce the displaced test/branch.
 stub=bytes.fromhex('40e733f9fffff900fffff90433c3fffff9005279fffff90246df4a38fad866064ef9001fadbe4ef9001fadac')
 rom_patches=[dict(offset=0x1fada6,expected='4a38fad86712',replacement='4ef9003ff000'),dict(offset=0x3ff000,expected='00'*len(stub),replacement=stub.hex())]
for f,name in enumerate(FIGHTERS):
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
  def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
  for mode in ('idle','jump','hp-miss','hp-hit','hp-block','hk-miss','hk-hit','hk-block','uppercut','shot-miss','rush-miss'):
   assert core.retro_unserialize(state,len(state))
   for port in (0,1):core.retro_set_controller_port_device(port,device)
   gap=64 if mode in ('hp-hit','hp-block','hk-hit','hk-block','uppercut') else 200
   for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,442+gap),(0xcc4a,0)):put(a,v)
   trace=[]
   for t in range(125):
    keys=[]
    if mode=='jump' and 12<=t<16:keys=[4]
    if mode.startswith('hp-') and 12<=t<16:keys=[10]
    if mode.startswith('hk-') and 12<=t<16:keys=[11]
    if mode=='uppercut':keys=([5] if 4<=t<40 else [])+([10] if 12<=t<16 else [])
    if mode in ('shot-miss','rush-miss'):
     pattern=(PROJECTILES if mode=='shot-miss' else RUSHES)[f];j=(t-12)//6
     keys=pattern[j] if 0<=j<len(pattern) and (t-12)%6<5 else []
     if f==1 and 6<=t<18+len(pattern)*6:keys=list(set(keys+[0]))
     if f==3 and mode=='shot-miss':keys=[10] if 12<=t<14 else [6] if 16<=t<20 else [6,1] if 20<=t<23 else []
     if f==5 and mode=='rush-miss':keys=[7] if 12<=t<17 else [7,11] if 24<=t<29 else []
    advance(keys,[0] if mode.endswith('-block') else [])
    row=dict(field=t,sound=word(0xfa32),bank=word(0xfa58),caster=word(0xcab4),action=word(0xcafc),victim=word(0xcbb4),health=word(0xcbb6),x=word(0xcb48),y=word(0xcb4c),victim_y=word(0xcc4c))
    if requests:row.update(request=word(0xf900),count=word(0xf902),previous=word(0xf904))
    trace.append(row)
   events=[r for i,r in enumerate(trace) if i==0 or (r['count']!=trace[i-1]['count'] if requests else (r['sound'],r['bank'])!=(trace[i-1]['sound'],trace[i-1]['bank']))]
   cases.append(dict(fighter=name,mode=mode,trace=trace,events=events));print(name,mode,[(r['field'],r.get('request',r['sound']),r['bank']>>9) for r in events],flush=True)
 capture(end=0,start=999999,output=('sound-common-' if common else 'sound-requests-' if requests else 'sound-events-')+name,resume=R/f'build/strikes-{name}/final.state',six_button=True,experiment=experiment,rom_patches=rom_patches)
differences=[]
if requests:
 original=json.loads((O/'native-sound-events.json').read_text())
 for a,b in zip(cases,original['cases']):
  assert a['fighter']==b['fighter'] and a['mode']==b['mode']
  changed=[i for i,(r,s) in enumerate(zip(a['trace'],b['trace'])) if {k:r[k] for k in s}!=s]
  if changed:differences.append(dict(fighter=a['fighter'],mode=a['mode'],fields=changed))
 if not common:assert not differences,differences
(O/('native-sound-common-requests.json' if common else 'native-sound-requests.json' if requests else 'native-sound-events.json')).write_text(json.dumps(dict(source_sha256=EXPECTED,method='Instrumented requests before native priority filtering' if requests else 'Native PCM request ID FA32 and queued sample bank FA58; no code patches',rom_patches=rom_patches,cases=cases,instrumentation_differences=differences),indent=2))
