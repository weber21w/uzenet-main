"""Publish ROM 25 through audited AccountStore; preserve shared browser files."""
from pathlib import Path
import hashlib,json,os,shutil,sqlite3,sys

r=Path('/home/ubuntu/releases/jumpnbump-build32-20261027')
site=Path('/opt/uzenet/uzenet-site/try')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('JNBBOT01',include_unpublished=True)
assert old and old['id']==25 and old['published']
assert old['build']==23 and old['sha256']=='3274ed910972660776568bb5b0a55372118d7dff3101739642dc3f8467fc7057'
for name,digest in json.loads((r/'manifest.json').read_text()).items():assert sha(r/name)==digest,name
blob=(r/'JUMPNBMP.UZE').read_bytes();digest=hashlib.sha256(blob).hexdigest()
assert digest=='25d2b00bfe0da99a98f60ac0e6803c5297fbd6af40044d9fac036a68f5d87e44'
assert len(blob)==1127424
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'JNBBOT01',32)
smoke=json.loads((r/'live-release.json').read_text())
assert smoke['rom_sha256']==digest and all(smoke[k] for k in ('passed','title','solo_start','late_join','physical_button_mapping','button_b'))
for name in ('motion-browser','respawn-browser'):
    result=json.loads((r/(name+'.json')).read_text())
    assert result['passed'] and result['rom_sha256']==digest
for mode,attempts in (('local',20000),('seed7',20000),('capacity',4000),('host',2000),('client',2000)):
    result=json.loads((r/('collect32-final2-'+mode+'-results.json')).read_text())
    assert result['complete'] and result['rom_sha256']==digest
    assert result['pixel_oracle_attempts']==attempts and not result['invalid_load_attempts']
    assert result['ram_tiles_per_attempt']==36
    if mode in ('local','seed7','capacity'):assert result['passed'] and result['late']==0
assert 'PASS complete host worlds' in (r/'collect32-final-host-tests.log').read_text()
assert 'linked CALL timing validation: PASS' in (r/'collect32-final2-build.log').read_text()
shared={name:sha(site/name) for name in ('index.html','build.json','source.tar.gz','cuzebox-jnb10.js','cuzebox-jnb10.wasm')}
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor
    backup=r/'accounts-before.db';assert not backup.exists()
    fd=os.open(backup,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600);os.close(fd)
    with sqlite3.connect(backup) as target:db.backup(target)
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
(r/'shared-before.json').write_text(json.dumps(shared,indent=2)+'\n')
downloads=site.parent/'downloads/jumpnbump-32';assert not downloads.exists()
shutil.copytree(r/'downloads',downloads);downloads.chmod(0o755)
for p in downloads.iterdir():p.chmod(0o644)
roms=Path('/var/lib/uzenet/roms');target=roms/('jumpnbump-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
fresh=store.get_official_rom(25)
assert fresh['build']==old['build'] and fresh['sha256']==old['sha256'],'Concurrent ROM edit'
notes=('Assembly rendering optimization through build 32, including sorted insertion-pointer reuse and SPI edge-cache scratch fix. '
       'All 44,000 local maximum 36-tile stress updates meet their raster deadline; minimum search margins 2,511 and 2,413 cycles. '
       'Collector work reduced 5.9%; whole local preparation 0.31%. '
       'Known online timing limitation: synthetic host/client workloads still miss 1,786/1,798 of 2,000 deadlines; online rendering can remain choppy. '
       'Includes title/menu, B jump, foreground masks and blinking respawn protection. '
       'Audio 15,180 Hz; smaller SPI RAM enables SFX only, 2/4 MiB music and SFX. '
       'Browser uses matching public build-10 JB/1 endpoint. Hardware needs rebuilt matching firmware; untested on physical hardware. '
       'Players need build 32. Keep JUMPNBMP.UZE with its SD asset trailer. '
       'Details: /downloads/jumpnbump-32/README.txt; game source: /downloads/jumpnbump-32/source.tar.gz; '
       'corresponding browser source: /downloads/jumpnbump-32/browser-source.tar.gz.')
result=store.update_official_rom(actor[0],25,'JNBBOT01',32,"Jump'n Bump",'2026-10-27 build 32 (development)',
    'Four-rabbit platform combat. Start online with bots; late humans replace bots. Requires SPI RAM. Development build.',
    notes,'JUMPNBMP.UZE',target.name,len(blob),digest,'local-deploy')
assert result['build']==32 and result['sha256']==digest
assert all(sha(site/n)==h for n,h in shared.items()),'Shared site unexpectedly changed'
(r/'deployment.json').write_text(json.dumps({'id':result['id'],'build':result['build'],'sha256':digest,'shared_browser_unchanged':True},indent=2)+'\n')
print((r/'deployment.json').read_text())
