"""Check Sagat's packed bank, source provenance, and labeled voice mappings."""
import hashlib,json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';j=json.loads((R/'build/recovered-combat/sagat.json').read_text());m=json.loads((O/'assets.json').read_text());b=(R/'build/recovered-combat/sagat.bin').read_bytes();pack=(O/'WALK.DAT').read_bytes()
assert pack[m['sagat_offset']:m['sagat_offset']+len(b)]==b
for p,d in j['source_sha256'].items():assert hashlib.sha256((R/p).read_bytes()).hexdigest()==d,p
assert len(j['profiles'])==72 and len(j['combat'])<256
for i,(first,n) in enumerate(j['profiles']):
 assert 0<n<256 and first+n<=len(j['frames'])
 assert struct.unpack_from('<HB',b,i*3)==(first,n)
 for f in j['frames'][first:first+n]:assert f[0]<81 and f[4]<len(j['combat'])
 if i in list(range(30,36))+list(range(42,45)):
  release=[f for f in j['frames'][first:first+n] if f[3]&2];assert len(release)==1 and not release[0][3]&1
voices=m['audio_voice_ids'][2]
assert len([c for c in m['audio_sfx_clips'] if c['fighter']=='Sagat'])==17
for e,c in zip(m['audio_voice_events'],voices):assert c!=255 and m['audio_sfx_clips'][c]['fighter']=='Sagat' and m['audio_sfx_clips'][c]['event']==e
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),profiles=72,animation_updates=len(j['frames']),combat_records=len(j['combat']),bank_bytes=len(b),poses=81,sfx_clips=17,voice_mappings=9)
(O/'sagat-data-checks.json').write_text(json.dumps(report,indent=2));print(report)
