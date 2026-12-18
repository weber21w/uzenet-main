"""Reproduce the secondary sweep cue manifest from the supplied source ROM."""
import hashlib,json,struct
from pathlib import Path
from capture_reference import EXPECTED

R=Path(__file__).resolve().parents[1];O=R/'build/actors'
rom=next((R/'assets').glob('*.md'));raw=rom.read_bytes();assert hashlib.sha256(raw).hexdigest()==EXPECTED
reference=json.loads((O/'sweep-recovery-reference.json').read_text());assert reference['source_sha256']==EXPECTED
case=reference['cases'][4];event=next(e for e in case['events'] if e['sound']==71)
assert case['fighter']=='raiden' and event['field']-case['contact']==17
a,n,period=struct.unpack_from('>IHH',raw,0x281c50+71*8);a&=0xffffff
assert (n,period)==(7053,106) and event['bank']>>9==71 and event['bank']&255==a>>15
manifest=json.loads((R/'tools/audio_cues.json').read_text())
manifest['clips']=[c for c in manifest['clips'] if c['runtime_id']<64]
assert [c['runtime_id'] for c in manifest['clips']]==list(range(45,64))
manifest['clips'].append(dict(name='sweep-raiden-recovery',runtime_id=64,native_id=71,source=rom.name,source_sha256=EXPECTED,source_kind='native-pcm',native_address=a,native_bytes=n,native_rate=8000,native_period=period,native_pcm_sha256=hashlib.sha256(raw[a:a+n]).hexdigest(),waveform_correlation=None,trim_start_seconds=0,trim_end_seconds=n/8000))
manifest.update(native_pcm_clips=5,resident_clip_ids=[45],cues_slot=2747392,sweep_secondary_events=[dict(fighter=4,field=17,native_id=71,runtime_id=64)])
for path in (R/'tools/audio_cues.json',O/'audio-cues.json'):
 if not path.exists() or json.loads(path.read_text())!=manifest:path.write_text(json.dumps(manifest,indent=2))
print('Verified native sweep request 71, contact +17, complete 7053-byte PCM')
