"""Run on uzenet.us: publish the verified build-62 cartridge and source downloads."""
from pathlib import Path
import argparse,hashlib,json,os,shutil,sqlite3,sys

parser=argparse.ArgumentParser();parser.add_argument('--inspect',action='store_true');args=parser.parse_args()
release=Path(__file__).resolve().parent;site=Path('/opt/uzenet/uzenet-site/try')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('JNBBOT01',include_unpublished=True)
if args.inspect:
    print(json.dumps(old,indent=2));raise SystemExit
from app import UzeNetApplication
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
expected='a2cbeec1558e242365d871e0d00b1dae1543d5b06e2d430c28d7d735cfa2ad74'
assert old and old['id']==25 and old['published']
assert old['build']==57 and old['sha256']=='47ea47d3f862e97a5665910ba9e27f7cfa14ce3b698360c182437096719af7aa','Catalog changed; inspect before publishing'
history=store.list_official_rom_releases(25)
assert max(v['build'] for v in history)<62,'A newer retained release already exists'
for name,digest in json.loads((release/'manifest.json').read_text()).items():
    assert sha(release/name)==digest,name
blob=(release/'JUMPNBMP.UZE').read_bytes()
assert hashlib.sha256(blob).hexdigest()==expected and len(blob)==1127424
UzeNetApplication._validate_uze_blob(blob)
assert UzeNetApplication._validate_uzenet_release_identity(blob,'JNBBOT01',62)
evidence=json.loads((release/'validation.json').read_text())
assert evidence['build']==62 and evidence['rom_sha256']==expected and evidence['passed']
assert evidence['current_cuex_render_updates']==22000 and evidence['render_deadline_misses']==0
assert evidence['source_archive_reproduces_rom']
shared_names=('index.html','build.json','source.tar.gz','cuzebox-jnb10.js','cuzebox-jnb10.wasm')
shared={name:sha(site/name) for name in shared_names}
assert shared['cuzebox-jnb10.js']=='c2365869da5a945a772a9a54e2d1bda7b022adef810a43d04392290f119c58de'
assert shared['cuzebox-jnb10.wasm']=='be9cc4e0a978b45f71b7dcf86249d06129948590e638656c6a7e908a3fa2210b'
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor
    backup=release/'accounts-before.db'
    fd=os.open(backup,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600);os.close(fd)
    with sqlite3.connect(backup) as target:db.backup(target)
(release/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
(release/'previous-history.json').write_text(json.dumps(history,indent=2)+'\n')
(release/'shared-before.json').write_text(json.dumps(shared,indent=2)+'\n')
downloads=site.parent/'downloads/jumpnbump-62'
if downloads.exists():
    assert {p.name for p in downloads.iterdir()}=={p.name for p in (release/'downloads').iterdir()}
    assert all(sha(downloads/p.name)==sha(p) for p in (release/'downloads').iterdir())
else:shutil.copytree(release/'downloads',downloads)
downloads.chmod(0o755)
for p in downloads.iterdir():p.chmod(0o644)
roms=Path('/var/lib/uzenet/roms');target=roms/('jumpnbump-'+expected+'.uze')
if target.exists():assert sha(target)==expected
else:
    with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
fresh=store.get_official_rom(25)
assert fresh['build']==old['build'] and fresh['sha256']==old['sha256'],'Concurrent catalog edit'
assert all(sha(site/name)==digest for name,digest in shared.items()),'Shared browser changed during staging'
notes=(
    'Development build 62: faster hand-tuned assembly rendering, a pruned private kernel and one original optional 8x8 yellow butterfly. '
    'The butterfly draws last and skips when tile capacity or preparation time is insufficient. '
    'Latest current-CUEX tests: 914,090 AVR collector cases and 22,000 rendering updates with zero deadline misses; '
    'minimum tested headroom is 6,209 host / 4,233 mixed client cycles. '
    'Source-row stepping and collector bounds reduce rendering work; flash uses 61,302 bytes, with 138 free. '
    'Retains 17-cycle bulk SPI timing, original SD/audio assets, LOCAL/UZENET menu, B jump, foreground masks and blinking respawn protection. '
    'These are emulator results, not physical hardware certification or a live online 60 Hz claim. '
    'Known issue: live online startup previously reported LINK ERROR E1 / invalid request 248; successful live startup and late join remain unestablished. '
    'All players need build 62. Keep the complete JUMPNBMP.UZE including its SD asset trailer. '
    'Hardware requires matching rebuilt custom firmware; no new ESP binary is supplied. '
    'Details: /downloads/jumpnbump-62/README.txt; source: /downloads/jumpnbump-62/source.tar.gz; '
    'corresponding unchanged browser source: /downloads/jumpnbump-62/browser-source.tar.gz.'
)
result=store.update_official_rom(actor[0],25,'JNBBOT01',62,"Jump'n Bump",'2026-10-30 build 62 (development)',
    'Four-rabbit platform combat. Local play and experimental online bot replacement. Requires SPI RAM. Development build; online startup has a known error.',
    notes,'JUMPNBMP.UZE',target.name,len(blob),expected,'local-deploy')
assert result['build']==62 and result['sha256']==expected
after_history=store.list_official_rom_releases(25)
assert {v['id'] for v in history}<={v['id'] for v in after_history},'Earlier release history changed'
unchanged=all(sha(site/name)==digest for name,digest in shared.items())
assert unchanged,'Shared browser assets changed'
deployment={'id':25,'build':62,'sha256':expected,'previous_build':old['build'],
            'shared_browser_unchanged':unchanged,'previous_release_history_retained':True}
(release/'deployment.json').write_text(json.dumps(deployment,indent=2)+'\n')
print(json.dumps(deployment,indent=2))
