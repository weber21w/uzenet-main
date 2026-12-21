"""Validate new fighter SPI banks, captured provenance, poses and mapped voices."""
import hashlib,json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
m=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes();cases=[]
for identity,name in ((3,'charlie'),(4,'chun-li')):
 j=json.loads((R/f'build/recovered-combat/{name}.json').read_text());b=(R/f'build/recovered-combat/{name}.bin').read_bytes();d=m['fighter_registry'][identity]
 assert pack[d[1]:d[1]+len(b)]==b
 for p,h in j['source_sha256'].items():assert hashlib.sha256((R/p).read_bytes()).hexdigest()==h,p
 poses=json.loads((R/f'build/extracted/{name}/poses.json').read_text());assert len(j['profiles'])==72
 for index,(first,count) in enumerate(j['profiles']):
  assert 0<count<256 and struct.unpack_from('<HB',b,index*3)==(first,count)
  frames=j['frames'][first:first+count];assert len(frames)==count
  for pose,lift,dx,flags,combat in frames:assert pose<len(poses) and combat<len(j['combat'])
  if index in (30,31,32) or (identity==3 and index in (42,43,44)):
   assert sum(bool(f[3]&2) for f in frames)==1
  if identity==4 and index in (42,43,44):assert any(j['combat'][f[4]][0]&8 for f in frames)
 actions=json.loads((R/f'assets/{name}-actions.json').read_text())
 assert pack[d[1]+d[5]:d[1]+d[5]+432]==bytes(a[k] for a in actions for k in ('gain','cost','voice','level','shot','contacts'))
 for event,clip in zip(m['audio_voice_events'],m['audio_voice_ids'][identity]):
  if clip!=255:assert m['audio_sfx_clips'][clip]['fighter'].lower()==name and m['audio_sfx_clips'][clip]['event']==event
 cases.append(dict(fighter=name,poses=len(poses),profiles=72,updates=len(j['frames']),combat_records=len(j['combat']),bank_bytes=len(b),source_files=len(j['source_sha256'])))
r=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),fighters=cases)
(O/'charge-data-checks.json').write_text(json.dumps(r,indent=2));print(r)
