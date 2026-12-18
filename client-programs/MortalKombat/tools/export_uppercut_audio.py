"""Export exact Sonya/Liu uppercut samples and measured reaction boundaries."""
import hashlib,json,struct
from pathlib import Path
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';rom=next((R/'assets').glob('*.md'));raw=rom.read_bytes();assert hashlib.sha256(raw).hexdigest()==EXPECTED
(O/'uppercut-sound-opt').mkdir(exist_ok=True)
reference=json.loads((O/'reaction-voices-reference.json').read_text());assert reference['source_sha256']==EXPECTED
native=[81,84,81,79,85,86,82];names=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion'];timing=[]
for f,name in enumerate(names):
 c=next(c for c in reference['cases'] if c['fighter']==name and c['mode']=='upper')
 contact=next(r['field'] for r in c['trace'] if r['health']<120);cue=next(r for r in c['events'] if r['sound']==native[f]);assert cue['field']==contact+1
 timing.append(dict(fighter=name,contact=contact,voice=cue['field'],native_id=native[f]))
m=json.loads((R/'tools/audio_cues.json').read_text());m['clips']=[c for c in m['clips'] if c['runtime_id']<59]
for ident,name,runtime in ((79,'uppercut-sonya',59),(86,'uppercut-liu',60)):
 a,n,period=struct.unpack_from('>IHH',raw,0x281c50+ident*8);a&=0xffffff;assert period==106
 m['clips'].append(dict(name=name,runtime_id=runtime,native_id=ident,source=rom.name,source_sha256=EXPECTED,source_kind='native-pcm',native_address=a,native_bytes=n,native_rate=8000,native_period=period,native_pcm_sha256=hashlib.sha256(raw[a:a+n]).hexdigest(),waveform_correlation=None,trim_start_seconds=0,trim_end_seconds=n/8000))
m.update(uppercut_native_ids=native,uppercut_clip_ids=[255,255,255,59,255,60,255],uppercut_voice_delay_fields=1,native_pcm_clips=4,recording_matches=12)
for p in (R/'tools/audio_cues.json',O/'audio-cues.json'):p.write_text(json.dumps(m,indent=2))
(O/'uppercut-sound-opt/timing.json').write_text(json.dumps(timing,indent=2));print(json.dumps(m['clips'][-2:],indent=2))
