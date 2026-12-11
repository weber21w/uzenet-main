"""Client-only build 3 update. Retains release history; never restarts game services."""
from pathlib import Path
import hashlib,json,os,shutil,sqlite3,sys
from urllib.request import urlopen
base=Path(__file__).resolve().parent;manifest=json.loads((base/'manifest.json').read_text())
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
for name,digest in manifest['files'].items():assert sha(base/name)==digest,'Upload damaged: '+name
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('FNCHNCK1',include_unpublished=True)
assert old and old['id']==35 and old['build']==2 and old['sha256']=='2be8ae48943753caa472227d5a0418ea68e85169d0ad8b9f865246182a62ebbb','Live catalog changed'
blob=(base/'FN_CHNCK.UZE').read_bytes();UzeNetApplication._validate_uze_blob(blob)
assert UzeNetApplication._validate_uzenet_release_identity(blob,'FNCHNCK1',3)
with store.connect() as db:actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
assert actor
backup=base/'before';backup.mkdir(mode=0o700)
with sqlite3.connect(store.database_path) as db,sqlite3.connect(backup/'accounts.db') as out:db.backup(out)
(backup/'accounts.db').chmod(0o600)
(backup/'catalog.json').write_text(json.dumps(dict(old),indent=2)+'\n')
digest=hashlib.sha256(blob).hexdigest();roms=Path('/var/lib/uzenet/roms');target=roms/('chinese-checkers-'+digest+'.uze')
if target.exists():assert sha(target)==digest
else:
    with target.open('xb') as out:out.write(blob)
target.chmod(0o640);owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
source=Path('/opt/uzenet/uzenet-site/try/chinese-checkers-source-build3.tar.gz')
assert not source.exists(),'Source URL already occupied'
shutil.copyfile(base/source.name,source);source.chmod(0o644)
result=store.update_official_rom(actor[0],35,'FNCHNCK1',3,'Chinese Checkers','Build 3',
    'Full-board 2/3/4/6-player Chinese checkers. Local and online human/bot games, flashing white cursor, gold move hints, bordered Back/Quit menu and direct SNES mouse input.',
    'Cursor flashes white at 5 Hz; move hints stay gold. Select or click MENU for BACK/QUIT. BACK resumes the draft; QUIT leaves the game/table. Local games pause in the menu; online play continues. Slower direct polling targets Nintendo and Hyperkin SNES-port mice; physical Hyperkin verification is pending. A picks/lands, B undoes, Start commits. Online host: Y for bots while waiting, Start fills seats. Shared HTTP: https://uzenet.us/chinese-checkers/ . Source: /try/chinese-checkers-source-build3.tar.gz',
    'FN_CHNCK.UZE',target.name,len(blob),digest,'local-deploy')
assert result['published'] and result['build']==3
with urlopen('http://127.0.0.1:5000/api/roms/35/download',timeout=10) as r:assert hashlib.sha256(r.read()).hexdigest()==digest
receipt={k:result[k] for k in ('id','room_rom_id','title','build','sha256','published')};receipt.update(service_url='https://uzenet.us/chinese-checkers/',service_restart=False,source_sha256=sha(source))
(base/'publication.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt),flush=True)
