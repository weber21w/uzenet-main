"""Add measured boss cues; retain explicit provenance for the native fallback."""
import hashlib,json,struct
from pathlib import Path
import numpy as np
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'boss-sound-opt'
rom=next((R/'assets').glob('*.md'));data=rom.read_bytes();assert hashlib.sha256(data).hexdigest()==EXPECTED
reference=json.loads((O/'boss-sound-reference.json').read_text());assert reference['observed_fields_match']
for case in reference['cases']:
 if not case['logged']:continue
 start=case['cast_start'];end=start+(60 if case['boss']=='goro' else 115)
 cue=38 if case['boss']=='goro' else 90
 events=[r for r in case['trace'][start:end] if r['count'] and r['request']==cue]
 assert len(events)==1,(case['boss'],case['mode'],'casting cue count')
 if cue==38:assert events[0]['field']==start
 else:assert 11<=events[0]['field']-start<=13
matches={r['native_id']:r['candidates'][0] for r in json.loads((O/'audio-cues-opt/fixed-38,90,31.json').read_text())}
manifest=json.loads((R/'tools/audio_cues.json').read_text());manifest['clips']=[c for c in manifest['clips'] if c['name'] not in ('cast-goro','cast-shang','skull-impact')]
for i,c in enumerate(manifest['clips']):c.setdefault('runtime_id',45+i)
for name,ident in [('cast-goro',38),('cast-shang',90),('skull-impact',31)]:
 raw,n,period=struct.unpack_from('>IHH',data,0x281c50+ident*8);a=raw&0xffffff
 c=dict(name=name,runtime_id={'cast-goro':54,'cast-shang':55,'skull-impact':56}[name],native_id=ident,native_pcm_sha256=hashlib.sha256(data[a:a+n]).hexdigest())
 if ident==90:
  c.update(source=rom.name,source_sha256=EXPECTED,source_kind='native-pcm',native_address=a,native_bytes=n,native_rate=8000,waveform_correlation=None,trim_start_seconds=0,trim_end_seconds=n/8000)
 else:
  m=matches[ident];assert m['correlation']>.93
  x=np.frombuffer(data[a:a+n],np.int8).astype(float);active=np.flatnonzero(abs(x)>max(1,abs(x).max()*.06));left=max(0,int(active[0])-8)
  start=max(0,m['offset_samples']/16000-left/m['native_rate'])
  c.update(source=m['source'],source_sha256=hashlib.sha256((R/'assets'/m['source']).read_bytes()).hexdigest(),waveform_correlation=m['correlation'],trim_start_seconds=start,trim_end_seconds=start+n/m['native_rate'])
 manifest['clips'].append(c)
manifest['clips'].sort(key=lambda c:c['runtime_id'])
count=sum(c.get('source_kind')=='native-pcm' for c in manifest['clips'])
manifest.update(source_pcm_installed=bool(count),native_pcm_clips=count,recording_matches=len(manifest['clips'])-count,boss_cast_clip_ids=[54,55],boss_cast_ticks=[0,12],skull_impact_clip_id=56)
for p in (R/'tools/audio_cues.json',O/'audio-cues.json'):p.write_text(json.dumps(manifest,indent=2))
print(json.dumps(manifest['clips'][-3:],indent=2))
