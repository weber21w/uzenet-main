"""Publish the user-approved development release; retain prior assets and audit."""
from pathlib import Path
import hashlib,json,os,re,shutil,sqlite3,sys

r=Path('/home/ubuntu/releases/jumpnbump-build10-20261026')
site=Path('/opt/uzenet/uzenet-site/try')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication

store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('JNBBOT01',include_unpublished=True)
assert old and old['id']==25
if '--inspect' in sys.argv:
    print(json.dumps({k:old[k] for k in ('id','build','sha256','published')}));raise SystemExit
assert old['build']==6 and old['sha256']=='87c44a3d1a0f267704ef85f56e6ea9e627e6646b3c5f0521bc7b9b122f3d12dd'
for name,digest in json.loads((r/'manifest.json').read_text()).items():assert sha(r/name)==digest,name
for before,name in [('index-before.html','index.html'),('build-before.json','build.json'),('public-source-before.tar.gz','source.tar.gz')]:
    assert sha(site/name)==sha(r/before),'Production changed: '+name
blob=(r/'JUMPNBMP.UZE').read_bytes();digest=hashlib.sha256(blob).hexdigest()
assert digest=='5ffb431d2d2311c3c78bd26b2cf72be8cfbc298462b44fd09497187eb3b20b5b'
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'JNBBOT01',10)
if '--stage' in sys.argv:
    for name,source in [('cuzebox-jnb10.js',r/'cuzebox-jnb10.js'),('cuzebox-jnb10.wasm',r/'cuzebox-jnb10.wasm'),('jnb10-source.tar.gz',r/'downloads/browser-source.tar.gz')]:
        p=site/name
        if p.exists():assert sha(p)==sha(source)
        else:shutil.copyfile(source,p);p.chmod(0o644)
    html,count=re.subn(r'src="cuzebox-nativebots\.js[^" ]*"','src="cuzebox-jnb10.js?v=10"',(site/'index.html').read_text())
    assert count==1
    html=html.replace('href="source.tar.gz"','href="jnb10-source.tar.gz"')
    candidate=site/'jumpnbump10-candidate.html'
    candidate.write_text(html);candidate.chmod(0o644)
    print('Staged /try/jumpnbump10-candidate.html; default page and catalog unchanged.')
    raise SystemExit
test=json.loads((r/'stream-rate.json').read_text())
assert test['rom_sha256']==digest and all(s['stage']==3 for s in test['after'])
assert (r/'smoke-passed.json').is_file(),'Run staged browser smoke first'
smoke=json.loads((r/'smoke-passed.json').read_text())
assert smoke['rom_sha256']==digest and all(smoke[k] for k in ('passed','title','solo_start','late_join','physical_button_mapping','button_b'))
assert 'PASS 4-player lossless' in (r/'stream-endpoint.log').read_text()
assert 'PASS complete host worlds' in (r/'stream-host.log').read_text()
assert 'PASS 4096 KiB' in (r/'stream-audio.log').read_text()

with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor
    backup=r/'accounts-before.db';assert not backup.exists()
    with sqlite3.connect(backup) as target:db.backup(target)
    backup.chmod(0o600)
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
backups=r/'public-before';backups.mkdir()
for name in ('index.html','build.json','source.tar.gz'):shutil.copy2(site/name,backups/name)
downloads=site.parent/'downloads/jumpnbump-10';assert not downloads.exists()
shutil.copytree(r/'downloads',downloads)
downloads.chmod(0o755)
for p in downloads.iterdir():p.chmod(0o644)
roms=Path('/var/lib/uzenet/roms');target=roms/('jumpnbump-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)

def put(name,data):
    p=site/name;tmp=site/('.'+name+'.jnb10-staging')
    with tmp.open('xb') as f:f.write(data)
    tmp.chmod(0o644);os.replace(tmp,p)

index=(site/'index.html').read_text()
html,count=re.subn(r'src="cuzebox-nativebots\.js[^" ]*"','src="cuzebox-jnb10.js?v=10"',index)
assert count==1
meta=json.loads((site/'build.json').read_text())
meta['active_browser']='cuzebox-jnb10.js'
for feature in ['jumpnbump-jb1-full-duplex-v1','snapshot-uart-output-serialization-v1']:
    if feature not in meta['features']:meta['features'].append(feature)
meta['sha256'].update({n:sha(site/n) for n in ('cuzebox-jnb10.js','cuzebox-jnb10.wasm')})
meta['sha256']['source.tar.gz']=sha(r/'downloads/browser-source.tar.gz')
changed=[]
try:
    for name,data in [('source.tar.gz',(r/'downloads/browser-source.tar.gz').read_bytes()),('build.json',(json.dumps(meta,indent=2)+'\n').encode()),('index.html',html.encode())]:
        assert sha(site/name)==sha(backups/name),'Concurrent edit: '+name
        put(name,data);changed.append(name)
    result=store.update_official_rom(actor[0],25,'JNBBOT01',10,"Jump'n Bump",'2026-10-26 build 10 (development)',
        'Four-rabbit platform combat. Start online with bots; late humans replace bots. Requires SPI RAM. Development build; browser performance remains below 60 Hz.',
        'Field-driven full-duplex state streaming using the RCF1 transport; removes interpolation. Includes gameplay assembly from builds 8/9, 64-byte UART rings, cycle-balanced HSync flow control and assembly SPI block copies. Retains logo/menu, BTN_B jumping, foreground masks, blinking respawn protection and 15,180 Hz audio. Portable two/four-player transport tests deliver 60 Hz, but actual browser gameplay remains below target: latest isolated test measured 45.35 host steps/s and 38.43-40.29 updates/s per rabbit. Occasional blank fields and startup audio underruns remain. Physical hardware is untested. Both players need build 10. Browser includes the matching JB/1 endpoint; hardware needs rebuilt firmware from the included sources, not the old build-1 binary. Keep JUMPNBMP.UZE with its SD asset trailer. Source and details: /downloads/jumpnbump-10/README.txt.',
        'JUMPNBMP.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
    for name in reversed(changed):put(name,(backups/name).read_bytes())
    raise
(r/'deployment.json').write_text(json.dumps({'id':result['id'],'build':result['build'],'sha256':digest,'browser':meta['active_browser']},indent=2)+'\n')
print((r/'deployment.json').read_text())
