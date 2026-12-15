"""Publish the tested full-rate ADPCM release, retaining build 2 in catalog history."""
from pathlib import Path
import hashlib,json,os,shutil,sqlite3,sys
r=Path('/home/ubuntu/releases/jumpnbump-build3-20261025')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
for name,digest in json.loads((r/'manifest.json').read_text()).items():assert sha(r/name)==digest
test=json.loads((r/'live-release.json').read_text())
assert all(test[k] for k in ('passed','title','delayed_connect','local','retry','solo_start','late_join','physical_button_mapping'))
audio=json.loads((r/'audio-playback.json').read_text())
assert audio['passed'] and audio['rate']==15180
assert {v['banks'] for v in audio['results']}=={2,32,64}
for v in audio['results']:
 assert v['title']['music']==int(v['banks']>=32)
 assert len({p['underruns'] for p in v['samples']})==1
blob=(r/'JUMPNBMP.UZE').read_bytes()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'JNBBOT01',3)
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('JNBBOT01',include_unpublished=True)
assert old and old['id']==25 and old['build']==2 and old['sha256']=='5c075cc9546e84c76b80b76839f9eaef44c10070a66459f208ee71d254613e55'
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
 assert actor
 backup=r/'accounts-before.db';assert not backup.exists()
 with sqlite3.connect(backup) as dest:db.backup(dest)
 backup.chmod(0o600)
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
roms=Path('/var/lib/uzenet/roms');digest=hashlib.sha256(blob).hexdigest()
target=roms/('jumpnbump-'+digest+'.uze');assert not target.exists()
downloads=Path('/opt/uzenet/uzenet-site/downloads/jumpnbump-3');assert not downloads.exists()
shutil.copytree(r/'downloads',downloads);downloads.chmod(0o755)
for file in downloads.iterdir():file.chmod(0o644)
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
result=store.update_official_rom(actor[0],25,'JNBBOT01',3,"Jump'n Bump",'2026-10-25 build 3',
 'Four-rabbit platform combat with 15,180 Hz ADPCM sound. Choose Local or UzeNet. START online with bots; late humans replace bots. 128 KiB RAM: SFX only; 2 MiB/4 MiB: music and SFX.',
 'Adds startup SPI RAM detection and full-rate MegaBomber fast16 ADPCM4 music/SFX. Smaller RAM uses SFX-only without lowering sound quality. Standard 2 MiB/4 MiB devices fit all three music tracks; 128 KiB through 1 MiB use SFX-only. Keep JUMPNBMP.UZE on SD: its trailer contains the assets. Includes faster connection-handshake polling and correct physical controller-bit decoding. Verified browser title/local/retry/waiting/solo start/late join and remote input, 128 KiB/2 MiB/4 MiB audio playback, native sustained gameplay/music loops without new underruns, sanitizers and four-human Room tests. Firmware unchanged: /downloads/jumpnbump-1/esp8266-uzebox-pa7.zip. Source: /downloads/jumpnbump-3/source.tar.gz. Physical hardware remains untested.',
 'JUMPNBMP.UZE',target.name,len(blob),digest,'local-deploy')
(r/'deployment.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({'id':result['id'],'build':result['build'],'sha256':digest}))
