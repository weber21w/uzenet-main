"""Publish ROM 25 through AccountStore; retain the shared browser unchanged."""
from pathlib import Path
import hashlib,json,os,shutil,sqlite3,sys
r=Path('/home/ubuntu/releases/jumpnbump-build23-20261027')
site=Path('/opt/uzenet/uzenet-site/try')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('JNBBOT01',include_unpublished=True)
assert old and old['id']==25 and old['published']
assert old['build']==10 and old['sha256']=='5ffb431d2d2311c3c78bd26b2cf72be8cfbc298462b44fd09497187eb3b20b5b'
for name,digest in json.loads((r/'manifest.json').read_text()).items():assert sha(r/name)==digest,name
blob=(r/'JUMPNBMP.UZE').read_bytes();digest=hashlib.sha256(blob).hexdigest()
assert digest=='3274ed910972660776568bb5b0a55372118d7dff3101739642dc3f8467fc7057'
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'JNBBOT01',23)
smoke=json.loads((r/'online-preflight.json').read_text())
assert smoke['rom_sha256']==digest and all(smoke[k] for k in ('passed','title','solo_start','late_join','physical_button_mapping','button_b'))
stress=json.loads((r/'spring-stress-results.json').read_text())
assert stress['build']==23 and stress['rom_sha256']==digest
assert all(v['blank_fields']==0 and v['fields']==4000 for v in stress['results'])
assert 'PASS complete host worlds' in (r/'focus23-host.log').read_text()
assert 'linked CALL timing validation: PASS' in (r/'focus23-build.log').read_text()
shared={name:sha(site/name) for name in ('index.html','build.json','source.tar.gz','cuzebox-jnb10.js','cuzebox-jnb10.wasm')}
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor
    backup=r/'accounts-before.db';assert not backup.exists()
    # Create private before writing, including while the backup is in progress.
    fd=os.open(backup,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600);os.close(fd)
    with sqlite3.connect(backup) as target:db.backup(target)
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
(r/'shared-before.json').write_text(json.dumps(shared,indent=2)+'\n')
downloads=site.parent/'downloads/jumpnbump-23';assert not downloads.exists()
shutil.copytree(r/'downloads',downloads);downloads.chmod(0o755)
for p in downloads.iterdir():p.chmod(0o644)
roms=Path('/var/lib/uzenet/roms');target=roms/('jumpnbump-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
fresh=store.get_official_rom(25)
assert fresh['build']==old['build'] and fresh['sha256']==old['sha256'],'Concurrent ROM edit'
result=store.update_official_rom(actor[0],25,'JNBBOT01',23,"Jump'n Bump",'2026-10-27 build 23 (development)',
    'Four-rabbit platform combat. Start online with bots; late humans replace bots. Requires SPI RAM. Development build.',
    'Assembly gameplay, input/bot/event traversal, camera and spring VRAM updates through build 23. Controlled four-rabbit spring test: 0 black fields in 4,000 versus build 20 at 62/4,000; no audio underruns. Ordinary gameplay is not proven flicker-free or sustained 60 Hz. Includes title/menu, B jump, foreground masking and blinking respawn protection. Audio remains 15,180 Hz; smaller SPI RAM enables SFX only, 2/4 MiB enables music. Browser runtime remains the matching public build-10 JB/1 endpoint. Hardware needs rebuilt matching custom firmware, not the old build-1 binary; hardware remains untested. Both players need build 23. Keep JUMPNBMP.UZE with its SD asset trailer. Sources and details: /downloads/jumpnbump-23/README.txt; game source: /downloads/jumpnbump-23/source.tar.gz; corresponding browser source: /downloads/jumpnbump-23/browser-source.tar.gz.',
    'JUMPNBMP.UZE',target.name,len(blob),digest,'local-deploy')
assert all(sha(site/n)==h for n,h in shared.items()),'Shared site unexpectedly changed'
(r/'deployment.json').write_text(json.dumps({'id':result['id'],'build':result['build'],'sha256':digest,'shared_browser_unchanged':True},indent=2)+'\n')
print((r/'deployment.json').read_text())
