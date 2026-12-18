"""Export close knee reactions (historical 'sweep' captures) and touchdown."""
import hashlib,json,struct
from pathlib import Path
import numpy as np
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';rom=next((R/'assets').glob('*.md'));raw=rom.read_bytes();assert hashlib.sha256(raw).hexdigest()==EXPECTED
reference=json.loads((O/'reaction-voices-reference.json').read_text());assert reference['source_sha256']==EXPECTED
native=[18,18,18,48,18,53,18];names=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
for f,name in enumerate(names):
 c=next(c for c in reference['cases'] if c['fighter']==name and c['mode']=='sweep')
 assert c['damage']==18 and any(r['sound']==native[f] for r in c['events'])
 if f in (0,1,2,6):
  landing=next(r for r in c['events'][1:] if r['sound']==3);assert landing['y']==c['trace'][0]['y']
# Uppercut arena request 83 is above the floor; it is not a landing cue.
c=next(c for c in reference['cases'] if c['fighter']==names[0] and c['mode']=='upper')
assert next(r for r in c['events'] if r['sound']==83)['y']>32767
assert next(r for r in c['events'][1:] if r['sound']==3)['y']==104
m=json.loads((R/'tools/audio_cues.json').read_text())
for i,c in enumerate(m['clips']):c.setdefault('runtime_id',45+i)
floor=next(c for c in m['clips'] if c['name']=='floor-impact');a,n,p=struct.unpack_from('>IHH',raw,0x281c50+3*8);a&=0xffffff
floor.update(native_id=3,source=rom.name,source_sha256=EXPECTED,source_kind='native-pcm',native_address=a,native_bytes=n,native_rate=8000,native_pcm_sha256=hashlib.sha256(raw[a:a+n]).hexdigest(),waveform_correlation=None,trim_start_seconds=0,trim_end_seconds=n/8000)
matches={r['native_id']:r['candidates'][0] for r in json.loads((O/'audio-cues-opt/fixed-79,85,86,18,48,53.json').read_text())}
m['clips']=[c for c in m['clips'] if c['name'] not in ('sweep-male','sweep-sonya')]
for ident,name,runtime in ((18,'sweep-male',57),(48,'sweep-sonya',58)):
 match=matches[ident];assert match['correlation']>.98
 a,n,p=struct.unpack_from('>IHH',raw,0x281c50+ident*8);a&=0xffffff;x=np.frombuffer(raw[a:a+n],np.int8).astype(float);active=np.flatnonzero(abs(x)>max(1,abs(x).max()*.06));left=max(0,int(active[0])-8)
 start=max(0,match['offset_samples']/16000-left/match['native_rate'])
 m['clips'].append(dict(name=name,runtime_id=runtime,native_id=ident,source=match['source'],source_sha256=hashlib.sha256((R/'assets'/match['source']).read_bytes()).hexdigest(),native_pcm_sha256=hashlib.sha256(raw[a:a+n]).hexdigest(),waveform_correlation=match['correlation'],trim_start_seconds=start,trim_end_seconds=start+n/match['native_rate']))
assert matches[53]['correlation']>.98 and matches[53]['source']=='sfx/liukang/mk1-00224.mp3'
m['clips'].sort(key=lambda c:c['runtime_id'])
count=sum(c.get('source_kind')=='native-pcm' for c in m['clips'])
m.pop('sweep_native_ids',None);m.pop('sweep_clip_ids',None);m.pop('liu_sweep_reuses',None)
m.update(knee_native_ids=native,knee_clip_ids=[57,57,57,58,57,41,57],source_pcm_installed=True,native_pcm_clips=count,recording_matches=len(m['clips'])-count,landing_native_id=3,liu_knee_reuses=41)
for p in (R/'tools/audio_cues.json',O/'audio-cues.json'):p.write_text(json.dumps(m,indent=2))
print(json.dumps(dict(knees=m['knee_clip_ids'],floor=floor,new_clips=m['clips'][-2:]),indent=2))
