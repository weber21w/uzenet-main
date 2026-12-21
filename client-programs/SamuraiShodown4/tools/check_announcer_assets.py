"""Audit supplied replacements, gain, ADPCM quality and permanent directory."""
import hashlib,json,struct
from pathlib import Path
import numpy as np
from audio_codec import decode_precedent,encode_precedent
from export_announcer_bank import convert,NAMES,SLOT
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda b:hashlib.sha256(b).hexdigest()
m=json.loads((O/'assets.json').read_text());data=(O/'WALK.DAT').read_bytes()
clips=m['audio_sfx_clips'];bank=data[m['announcer_disk_offset']:];results=[]
assert len(bank)==m['announcer_bytes'] and m['audio_descriptor_offset']==SLOT
assert m['asset_bytes']<=SLOT and SLOT+len(bank)<=m['audio_music_slot']
assert [c['label'] for c in clips if c['fighter']=='Announcer']==list(NAMES)
for c in clips:
 descriptor=struct.unpack_from('<IHBB',bank,c['id']*8)
 assert descriptor==(c['offset'],c['pairs'],c['first0'],c['first1'])
 if c['fighter'] not in ('Announcer','Misc'):continue
 pcm,quality=convert(R/c['source']);assert c['source_sha256']==quality['source_sha256']
 encoded=bank[c['offset']-SLOT:c['offset']-SLOT+c['bytes']]
 assert encoded==encode_precedent(pcm,2) and len(encoded)==2*c['pairs']
 target=np.frombuffer(pcm,np.uint8).astype(float)-128
 actual=np.frombuffer(decode_precedent(encoded,2,len(pcm)),np.uint8).astype(float)-128
 assert np.max(np.abs(target))<=113
 snr=float(10*np.log10(np.mean(target**2)/np.mean((actual-target)**2)))
 if c['fighter']=='Announcer':assert snr>8,(c['label'],snr)
 # Impacts/chimes have wider spectra than speech; retain their measured SNR
 # as a quality diagnostic, while enforcing exact codec/source integrity.
 results.append(dict(name=c['label'],id=c['id'],seconds=c['seconds'],bytes=c['bytes'],gain_db=round(c['gain_db'],2),snr_db=round(snr,2),rms_db=round(float(20*np.log10(np.sqrt(np.mean(target**2))/128)),2)))
# Incremental export must preserve every existing graphic/music/fighter byte.
previous=R/'default/SFA2.uze';old=previous.read_bytes()[61952:]
prefix=min(len(old),m['announcer_disk_offset'])
shot=m['fighter_projectiles']['Ryu'];assert data[:shot]==old[:shot] and data[shot+768:prefix]==old[shot+768:prefix]
from projectile_visibility import outline
from walk_reference import unpack
for phase in range(4):
 at=shot+phase*192
 if data[at:at+192]!=old[at:at+192]:
  assert np.array_equal(unpack(data[at:at+192],24),outline(unpack(old[at:at+192],24)))
report=dict(passed=True,rom_sha256=sha((O/'SFA2.uze').read_bytes()),archive_sha256=sha(data),clips=results,bank_bytes=len(bank),descriptor_count=len(clips),preserved_archive_prefix=prefix,source_clipping=False)
(O/'announcer-checks.json').write_text(json.dumps(report,indent=2));print(report)
