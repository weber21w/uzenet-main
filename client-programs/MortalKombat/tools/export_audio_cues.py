"""Build verified voice/landing clip mappings from native calls and waveforms."""
import hashlib,json,struct
from pathlib import Path
import numpy as np
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'audio-cues-opt'
events=json.loads((O/'native-sound-events.json').read_text());requests=json.loads((O/'native-sound-requests.json').read_text())
assert events['source_sha256']==requests['source_sha256']==EXPECTED
assert len(events['cases'])==len(requests['cases'])==77
for a,b in zip(events['cases'],requests['cases']):
 assert a['fighter']==b['fighter'] and a['mode']==b['mode']
 assert all({k:r[k] for k in s}==s for r,s in zip(b['trace'],a['trace']))
names=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion'];jump=[24,24,24,49,24,89,24];effort=[100,46,101,47,100,78,46]
for f,name in enumerate(names):
 case=next(c for c in requests['cases'] if c['fighter']==name and c['mode']=='jump')
 cue=next(r for r in case['events'][1:] if r['request']==jump[f]);first=next(r for r in case['trace'][12:] if r['y']<case['trace'][12]['y'])
 assert cue['field']==first['field'],(name,'takeoff sound')
 for mode in ('hp-miss','hk-miss'):
  case=next(c for c in requests['cases'] if c['fighter']==name and c['mode']==mode)
  assert any(12<=r['field']<=13 and r['request']==effort[f] for r in case['events']), (name,mode)
matches={r['native_id']:r['candidates'][0] for p in D.glob('fixed-*.json') for r in json.loads(p.read_text())}
rom=next((R/'assets').glob('*.md')).read_bytes();assert hashlib.sha256(rom).hexdigest()==EXPECTED;clips=[]
for name,ident in [('jump-male',24),('jump-sonya',49),('jump-liu',89),('effort-cage',100),('effort-male',46),('effort-subzero',101),('effort-sonya',47),('effort-liu',78),('floor-impact',83)]:
 match=matches[ident];assert match['correlation']>=.88,(ident,match)
 a,n,period=struct.unpack_from('>IHH',rom,0x281c50+ident*8);a&=0xffffff
 pcm=np.frombuffer(rom[a:a+n],np.int8).astype(float);active=np.flatnonzero(abs(pcm)>max(1,abs(pcm).max()*.06));left=max(0,int(active[0])-8)
 start=max(0,match['offset_samples']/16000-left/match['native_rate']);end=start+n/match['native_rate']
 clips.append(dict(name=name,native_id=ident,source=match['source'],source_sha256=hashlib.sha256((R/'assets'/match['source']).read_bytes()).hexdigest(),native_pcm_sha256=hashlib.sha256(rom[a:a+n]).hexdigest(),waveform_correlation=match['correlation'],trim_start_seconds=start,trim_end_seconds=end))
report=dict(source_sha256=EXPECTED,unpatched_vs_instrumented_fields=77*125,jump_native_ids=jump,effort_native_ids=effort,jump_clip_ids=[45,45,45,46,45,47,45],effort_clip_ids=[48,49,50,51,48,52,49],clips=clips,source_pcm_installed=False)
for path in (O/'audio-cues.json',R/'tools/audio_cues.json'):path.write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
