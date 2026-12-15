"""Publish tested build 4, retaining the current release and a private backup."""
from pathlib import Path
import hashlib,json,os,shutil,sqlite3,sys
r=Path('/home/ubuntu/releases/jumpnbump-build4-20261026')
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
benchmark=json.loads((r/'foreground-asm-benchmark.json').read_text())
blob=(r/'JUMPNBMP.UZE').read_bytes()
digest=hashlib.sha256(blob).hexdigest()
assert digest=='4ca6ace64667534b2c96b5ad11a561462b303accbbc3237dc122be694a0aa8e1'
assert test['rom_sha256']==audio['rom_sha256']==benchmark['rom_sha256']==digest
assert benchmark['passed'] and benchmark['avr_cases']==265868
assert all(s['stage']==3 for s in test['states'])
assert all(v['visible']>=v['total']/3 for v in test['video'])
assert test['button_b']
assert all(v['play']['stage']==3 and v['video']['visible']>=v['video']['total']/3 for v in audio['results'])
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'JNBBOT01',4)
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
downloads=Path('/opt/uzenet/uzenet-site/downloads/jumpnbump-4');assert not downloads.exists()
shutil.copytree(r/'downloads',downloads);downloads.chmod(0o755)
for file in downloads.iterdir():file.chmod(0o644)
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
result=store.update_official_rom(actor[0],25,'JNBBOT01',4,"Jump'n Bump",'2026-10-26 build 4',
 'Four-rabbit platform combat with original title art, 15,180 Hz audio, BTN_B/Up jump and blinking respawn protection. START online with bots; late humans replace bots. 128 KiB RAM: SFX only; 2 MiB/4 MiB: music and SFX.',
 'Adds the original forest/log title with Local/UzeNet menu, BTN_B jump, foreground scenery above sprites and 120 simulation ticks of blinking respawn invincibility. Fixes valid edge snapshots causing LINK ERROR. Adds startup SPI RAM detection and 15,180 Hz audio: ADPCM assets decode to PCM in SPI RAM at boot; smaller RAM uses SFX only, while 2 MiB/4 MiB enables music. Assembly optimizes sprite spans, background/edge restoration, foreground masking and SFX mixing. Verified 265,868 AVR cases, raster timing, browser local/retry/solo start/late join and 128 KiB/2 MiB/4 MiB audio. Paired 4,000-tick native runs reduced blank fields from 27 to 15; occasional blank fields and startup underruns remain. Physical hardware remains untested. Keep JUMPNBMP.UZE on SD with its asset trailer. Both online players need this build. Firmware unchanged: /downloads/jumpnbump-1/esp8266-uzebox-pa7.zip. Source: /downloads/jumpnbump-4/source.tar.gz.',
 'JUMPNBMP.UZE',target.name,len(blob),digest,'local-deploy')
(r/'deployment.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({'id':result['id'],'build':result['build'],'sha256':digest}))
