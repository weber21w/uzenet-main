"""Add measured sweep impact families, reusing Sonya's resident reaction."""
import hashlib,json,struct
from pathlib import Path
import numpy as np
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'audio-cues-opt';raw=next((R/'assets').glob('*.md')).read_bytes();assert hashlib.sha256(raw).hexdigest()==EXPECTED
reference=json.loads((O/'sweep-recovery-reference.json').read_text());native=[106,107,2,48,2,2,106];clips=[62,63,61,58,61,61,62]
for f,c in enumerate(reference['cases']):assert next(r for r in c['events'] if r['field']>=c['contact'])['sound']==native[f]
matches={r['native_id']:r['candidates'][0] for name in ('fixed-2,106.json','fixed-107.json') for r in json.loads((D/name).read_text())}
m=json.loads((R/'tools/audio_cues.json').read_text());m['clips']=[c for c in m['clips'] if c['runtime_id']<61]
for ident,name,runtime in ((2,'sweep-impact',61),(106,'sweep-cage-scorpion',62),(107,'sweep-kano',63)):
 match=matches[ident];assert match['correlation']>.94
 a,n,p=struct.unpack_from('>IHH',raw,0x281c50+ident*8);a&=0xffffff;x=np.frombuffer(raw[a:a+n],np.int8).astype(float);active=np.flatnonzero(abs(x)>max(1,abs(x).max()*.06));left=max(0,int(active[0])-8);start=max(0,match['offset_samples']/16000-left/match['native_rate']);source=match['source']
 m['clips'].append(dict(name=name,runtime_id=runtime,native_id=ident,source=source,source_sha256=hashlib.sha256((R/'assets'/source).read_bytes()).hexdigest(),native_pcm_sha256=hashlib.sha256(raw[a:a+n]).hexdigest(),waveform_correlation=match['correlation'],trim_start_seconds=start,trim_end_seconds=start+n/match['native_rate']))
m.update(sweep_impact_native_ids=native,sweep_impact_clip_ids=clips,recording_matches=15,native_pcm_clips=4)
for p in (R/'tools/audio_cues.json',O/'audio-cues.json'):p.write_text(json.dumps(m,indent=2))
print(json.dumps(m['clips'][-3:],indent=2))
