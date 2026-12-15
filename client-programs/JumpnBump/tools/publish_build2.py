"""Publish the tested title-menu fix, retaining build 1 in catalog history."""
from pathlib import Path
import hashlib,json,os,shutil,sqlite3,sys
r=Path('/home/ubuntu/releases/jumpnbump-build2-20261025')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
for name,digest in json.loads((r/'manifest.json').read_text()).items():assert sha(r/name)==digest
test=json.loads((r/'live-release.json').read_text())
assert all(test[k] for k in ('passed','title','delayed_connect','local','retry','solo_start','late_join'))
blob=(r/'JUMPNBMP.UZE').read_bytes()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'JNBBOT01',2)
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('JNBBOT01',include_unpublished=True)
assert old and old['id']==25 and old['build']==1 and old['sha256']=='2c1614e24c2eeb1b5857e13d56c11a24ef0d3406fc73b90728c37c19d6aa3e0b'
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
 assert actor
 backup=r/'accounts-before.db';assert not backup.exists()
 with sqlite3.connect(backup) as dest:db.backup(dest)
 backup.chmod(0o600)
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
roms=Path('/var/lib/uzenet/roms');digest=hashlib.sha256(blob).hexdigest()
target=roms/('jumpnbump-'+digest+'.uze');assert not target.exists()
downloads=Path('/opt/uzenet/uzenet-site/downloads/jumpnbump-2');assert not downloads.exists()
shutil.copytree(r/'downloads',downloads);downloads.chmod(0o755)
for file in downloads.iterdir():file.chmod(0o644)
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
result=store.update_official_rom(actor[0],25,'JNBBOT01',2,"Jump'n Bump",'2026-10-25 build 2',
 'Four-rabbit platform combat. Choose Local or UzeNet on the title screen. Start online alone with bots; late humans replace bots. Requires SPI RAM.',
 'Fixes LINK ERROR before START caused by boot-time connection attempts. Title menu selects Local/UzeNet with arrows and START. Connect the browser as guest or signed in before choosing UzeNet. START retries a failed connection without reloading. Separate START in the waiting area begins the match with bots; late humans inherit bots after a short pause. Verified delayed browser connection, local selection, failed handshake/retry, solo start and late admission. Firmware unchanged from build 1: /downloads/jumpnbump-1/esp8266-uzebox-pa7.zip. Source: /downloads/jumpnbump-2/source.tar.gz. Physical hardware remains untested.',
 'JUMPNBMP.UZE',target.name,len(blob),digest,'local-deploy')
(r/'deployment.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({'id':result['id'],'build':result['build'],'sha256':digest}))
