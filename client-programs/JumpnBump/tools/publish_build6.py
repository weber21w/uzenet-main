"""Publish tested build 6, retaining the current release and a private backup."""
from pathlib import Path
import hashlib,json,os,shutil,sqlite3,sys
r=Path('/home/ubuntu/releases/jumpnbump-build6-20261026')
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
menus=[json.loads((r/name).read_text()) for name in ('title5-menu-128.json','title5-menu-4m.json')]
progress=json.loads((r/'boot-progress.json').read_text())
blob=(r/'JUMPNBMP.UZE').read_bytes()
digest=hashlib.sha256(blob).hexdigest()
assert digest=='87c44a3d1a0f267704ef85f56e6ea9e627e6646b3c5f0521bc7b9b122f3d12dd'
assert test['rom_sha256']==audio['rom_sha256']==progress['rom_sha256']==digest
assert progress['passed']
assert {m['banks'] for m in menus}=={2,64}
assert all(m['passed'] and m['rom_sha256']==digest and m['walking_cursor'] and m['error_back_to_local'] and m['cancel_connect'] for m in menus)
assert all(s['stage']==3 for s in test['states'])
assert all(v['visible']>=v['total']/3 for v in test['video'])
assert test['button_b']
assert all(v['play']['stage']==3 and v['video']['visible']>=v['video']['total']/3 for v in audio['results'])
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'JNBBOT01',6)
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('JNBBOT01',include_unpublished=True)
assert old and old['id']==25 and old['build']==5 and old['sha256']=='e304b4d229238667d6ac174eb0481cfc38a94d4bfa078617f59123e152e3b1db'
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
 assert actor
 backup=r/'accounts-before.db';assert not backup.exists()
 with sqlite3.connect(backup) as dest:db.backup(dest)
 backup.chmod(0o600)
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
roms=Path('/var/lib/uzenet/roms');digest=hashlib.sha256(blob).hexdigest()
target=roms/('jumpnbump-'+digest+'.uze');assert not target.exists()
downloads=Path('/opt/uzenet/uzenet-site/downloads/jumpnbump-6');assert not downloads.exists()
shutil.copytree(r/'downloads',downloads);downloads.chmod(0o755)
for file in downloads.iterdir():file.chmod(0o644)
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
result=store.update_official_rom(actor[0],25,'JNBBOT01',6,"Jump'n Bump",'2026-10-26 build 6',
 'Four-rabbit platform combat. Centered original logo, walking bunny menu cursor, Local/UzeNet selection and B to return after a failed connection. START online with bots; late humans replace bots. 15,180 Hz audio; SPI RAM required.',
 'Reworks the title with a centered native-size original logo on black with no forest, LOCAL and UZENET on separate double-spaced lines, and an animated walking rabbit cursor. Removes bottom title instructions and audio-status text. Startup uses one active scanline with a white track filling red during loading, then restores normal video. Up selects Local and Down selects UzeNet. B cancels connecting or returns from LINK ERROR to the menu, allowing Local play; START still retries directly. B also retains its jump action during gameplay. Verified animated cursor and failure-to-local recovery at 128 KiB and 4 MiB, browser multiplayer and 128 KiB/2 MiB/4 MiB audio. Retains build 4 audio, foreground masking, respawn invincibility and assembly optimizations. Occasional gameplay blank fields and startup underruns remain; physical hardware remains untested. Keep JUMPNBMP.UZE on SD with its asset trailer. Both players need this build. Firmware unchanged: /downloads/jumpnbump-1/esp8266-uzebox-pa7.zip. Source: /downloads/jumpnbump-6/source.tar.gz.',
 'JUMPNBMP.UZE',target.name,len(blob),digest,'local-deploy')
(r/'deployment.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({'id':result['id'],'build':result['build'],'sha256':digest}))
