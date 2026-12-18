"""Add the male uppercut scream at each fighter's measured native pitch.

One native sample is replayed at four periods. native-uppercut-pitch.json holds
captures with only that sample muted; its onsets give 71.3 Hz per period unit.
Run after export_recovery_audio.py, then export_audio.py --preserve-existing.
"""
import hashlib,json,struct
from pathlib import Path
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';rom=next((R/'assets').glob('*.md'));raw=rom.read_bytes();assert hashlib.sha256(raw).hexdigest()==EXPECTED
m=json.loads((R/'tools/audio_cues.json').read_text());m['clips']=[c for c in m['clips'] if c['runtime_id']<65];assert [c['runtime_id'] for c in m['clips']]==list(range(45,65))
assert m['uppercut_native_ids']==[81,84,81,79,85,86,82]
for runtime,(ident,name) in enumerate(((81,'cage-subzero'),(84,'kano'),(85,'raiden'),(82,'scorpion')),65):
 a,n,period=struct.unpack_from('>IHH',raw,0x281c50+ident*8);a&=0xffffff;assert (a,n)==(2739968,7168);rate=round(71.3*period)
 m['clips'].append(dict(name='uppercut-'+name,runtime_id=runtime,native_id=ident,source=rom.name,source_sha256=EXPECTED,source_kind='native-pcm',native_address=a,native_bytes=n,native_rate=rate,native_period=period,native_pcm_sha256=hashlib.sha256(raw[a:a+n]).hexdigest(),waveform_correlation=None,trim_start_seconds=0,trim_end_seconds=n/rate))
m.update(uppercut_clip_ids=[65,66,65,59,67,60,68],resident_clip_ids=[45,65,66,67,68],native_pcm_clips=9)
for p in (R/'tools/audio_cues.json',O/'audio-cues.json'):p.write_text(json.dumps(m,indent=2))
