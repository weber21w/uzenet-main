"""Run as root from the uploaded release. Hash guards, backups and service rollback."""
from pathlib import Path
import hashlib,json,os,shutil,sqlite3,subprocess,sys,time
from urllib.request import urlopen
base=Path(__file__).resolve().parent;manifest=json.loads((base/'manifest.json').read_text())
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def run(*args):return subprocess.run(args,check=True,capture_output=True,text=True).stdout
paths={'adapter.py':Path('/opt/uzenet/fujinet/adapter.py'),
       'fujinet_gateway.py':Path('/opt/uzenet/uzenet-browser/fujinet_gateway.py'),
       'uzenet.js':Path('/opt/uzenet/uzenet-site/try/uzenet.js'),
       'index.html':Path('/opt/uzenet/uzenet-site/try/index.html'),
       'Caddyfile':Path('/etc/caddy/Caddyfile'),
       'all-games.conf':Path('/etc/systemd/system/uzenet-fujinet.service.d/all-games.conf')}
for name,target in paths.items():assert sha(target)==manifest['old'][name],'Live file changed: '+name
for name,digest in manifest['new'].items():assert sha(base/name)==digest,'Upload damaged: '+name
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
assert store.get_official_rom_by_room_id('FNCHNCK1',include_unpublished=True) is None,'Already published; review instead'
blob=(base/'FN_CHNCK.UZE').read_bytes();UzeNetApplication._validate_uze_blob(blob)
assert UzeNetApplication._validate_uzenet_release_identity(blob,'FNCHNCK1',2)
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
assert actor,'Founder account missing'
backup=base/'before';backup.mkdir(mode=0o700)
with sqlite3.connect(store.database_path) as db,sqlite3.connect(backup/'accounts.db') as target:db.backup(target)
(backup/'accounts.db').chmod(0o600)
unit='uzenet-chinese-checkers.service';(base/unit).write_text('''[Unit]
Description=Shared Chinese Checkers service for UzeNet and FujiNet
After=network.target
[Service]
User=uzenet
Group=uzenet
WorkingDirectory=/opt/uzenet/chinese-checkers
ExecStart=/usr/bin/python3 /opt/uzenet/chinese-checkers/checkers_service.py --bind 127.0.0.1 --port 8097
Restart=on-failure
RestartSec=2
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
IPAddressDeny=any
IPAddressAllow=localhost
MemoryMax=128M
[Install]
WantedBy=multi-user.target
''')
paths[unit]=Path('/etc/systemd/system')/unit
for name in ('checkers_engine.py','checkers_bots.py','checkers_service.py','geometry.json','PROTOCOL.md','ATARI_CLIENT.md'):
    paths[name]=Path('/opt/uzenet/chinese-checkers')/name
paths['chinese_checkers_adapter.py']=Path('/opt/uzenet/fujinet/chinese_checkers_adapter.py')
paths['chinese-checkers-source-build2.tar.gz']=Path('/opt/uzenet/uzenet-site/try/chinese-checkers-source-build2.tar.gz')
saved={}
for name,target in paths.items():
    if target.exists():shutil.copy2(target,backup/name);saved[name]=backup/name
    else:saved[name]=None
try:
    for name,target in paths.items():
        target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(base/name,target);target.chmod(0o644)
    run('python3','-m','py_compile','/opt/uzenet/chinese-checkers/checkers_service.py','/opt/uzenet/chinese-checkers/checkers_engine.py','/opt/uzenet/chinese-checkers/checkers_bots.py','/opt/uzenet/fujinet/adapter.py','/opt/uzenet/fujinet/chinese_checkers_adapter.py','/opt/uzenet/uzenet-browser/fujinet_gateway.py')
    run('caddy','validate','--config','/etc/caddy/Caddyfile','--adapter','caddyfile')
    run('systemctl','daemon-reload');run('systemctl','enable','--now','uzenet-chinese-checkers')
    for attempt in range(20):
        try:
            with urlopen('http://127.0.0.1:8097/health',timeout=2) as r:assert r.status==200
            break
        except OSError:
            if attempt==19:raise
            time.sleep(.5)
    run('systemctl','restart','uzenet-fujinet','uzenet-browser');run('systemctl','reload','caddy');time.sleep(2)
    run('systemctl','is-active','uzenet-chinese-checkers','uzenet-backgammon','uzenet-fujinet','uzenet-browser','uzenet-room','uzenet-identity','uzenet-radio','caddy')
    for port in range(8088,8093):
        with urlopen('http://127.0.0.1:%s/tables'%port,timeout=5) as r:assert r.status==200
    with urlopen('http://127.0.0.1:8093/health',timeout=5) as r:assert r.status==200
except BaseException:
    subprocess.run(['systemctl','disable','--now','uzenet-chinese-checkers'],capture_output=True)
    for name,target in paths.items():
        if saved[name]:shutil.copy2(saved[name],target)
        else:target.unlink(missing_ok=True)
    subprocess.run(['systemctl','daemon-reload'],capture_output=True)
    subprocess.run(['systemctl','restart','uzenet-fujinet','uzenet-browser'],capture_output=True)
    subprocess.run(['systemctl','reload','caddy'],capture_output=True);raise
# Publish only after healthy activation. Do not restore the DB over concurrent users.
digest=hashlib.sha256(blob).hexdigest();roms=Path('/var/lib/uzenet/roms');target=roms/('chinese-checkers-'+digest+'.uze')
with target.open('xb') as output:output.write(blob)
target.chmod(0o640);owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
result=store.create_official_rom(actor[0],'FNCHNCK1',2,'Chinese Checkers','Build 2',
    'Full-board Chinese checkers for 2, 3, 4 or 6 players. Local human/bot seat options, three bot levels and speeds, mouse controls, jump drafts and undo. Shared online human/bot tables.',
    'Practice or Hotseat: select BOT OPTIONS before starting. Online: tables 1-2 need 2 colors, 3-4 need 3, 5-6 need 4, 7-8 need 6. Host presses Y for bots while waiting; Start fills empty seats and begins. A picks/lands, B undoes, Start commits, Select leaves; L/R shoulders move diagonally. Silent mixer. FujiNet HTTP base: https://uzenet.us/chinese-checkers/ . No Atari client or public FujiNet lobby listing yet. Source: /try/chinese-checkers-source-build2.tar.gz',
    'FN_CHNCK.UZE',target.name,len(blob),digest,'local-deploy')
receipt={k:result[k] for k in ('id','room_rom_id','title','build','sha256','published')};receipt['service_url']='https://uzenet.us/chinese-checkers/'
(base/'publication.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt),flush=True)
