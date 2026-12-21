"""Audit the linked renamed-voice lookup and normal throw entry records."""
import hashlib,json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
m=json.loads((O/'assets.json').read_text());events=m['audio_voice_events'];rows=m['audio_voice_ids'];clips=m['audio_sfx_clips'];roster=json.loads((R/'assets/fighters.json').read_text());archive=(O/'WALK.DAT').read_bytes();audit=[]
for n,f in enumerate(roster):
 for clip in clips:
  if clip['fighter']!=f['name'] or not clip.get('label'):continue
  event=clip.get('event');used=event in events and rows[n][events.index(event)]==clip['id'];audit.append(dict(fighter=f['name'],file=clip['source'],event=event,mapped=used))
  if event in events:assert used,(f['name'],clip['label'])
a=m['audio_voice_offset'];assert archive[a:a+len(rows)*len(events)]==bytes(v for r in rows for v in r)
# Measured entry samples retain their opponent pose until its script starts.
source=json.loads((R/'build/recovered-combat/interaction-source.json').read_text());base=int((O/'interaction_assets.h').read_text().split('INTERACTION_OFFSET ')[1].split('UL')[0]);checks=0
for n,f in enumerate(roster):
 name=f.get('key',f['name'].lower());raw=(R/f'build/reference-timing/throw-{name}/interaction-steps.bin').read_bytes();samples=[raw[i+4:i+8196] for i in range(0,len(raw),8196)];samples=[r for r in samples if r[0x705]==4 and r[0x707]]
 frames=struct.unpack_from('<H',archive,base+n*15)[0]
 for i,r in enumerate(samples):
  if r[0x985]!=6:continue
  pose=r[0x9a1];wanted=source['ryu']['victim_poses'].index(pose) if pose in source['ryu']['victim_poses'] else 255
  assert archive[base+frames+i*8+5]==wanted,(name,i,pose);checks+=1
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),mapped=sum(c['mapped'] for c in audit),deferred=[c for c in audit if not c['mapped']],clips=audit,source_throw_pose_samples=checks)
(O/'voice-mapping-checks.json').write_text(json.dumps(report,indent=2));print('Mapped named clips:',report['mapped'],'source throw samples:',checks,'deferred:',len(report['deferred']))
