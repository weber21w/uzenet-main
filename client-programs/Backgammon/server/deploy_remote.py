"""Run on uzenet.us as root from the uploaded release directory.
Checks live-file hashes, retains backups and rolls back service/routing failures.
"""
from pathlib import Path
import hashlib
import json
import os
import shutil
import sqlite3
import subprocess
import sys
import time
from urllib.request import urlopen

base=Path(__file__).resolve().parent
manifest=json.loads((base/'manifest.json').read_text())
def sha(path):return hashlib.sha256(Path(path).read_bytes()).hexdigest()
def run(*args):return subprocess.run(args,check=True,capture_output=True,text=True).stdout
paths={'adapter.py':Path('/opt/uzenet/fujinet/adapter.py'),
       'fujinet_gateway.py':Path('/opt/uzenet/uzenet-browser/fujinet_gateway.py'),
       'uzenet.js':Path('/opt/uzenet/uzenet-site/try/uzenet.js'),
       'index.html':Path('/opt/uzenet/uzenet-site/try/index.html'),
       'Caddyfile':Path('/etc/caddy/Caddyfile')}
for name,target in paths.items():assert sha(target)==manifest['old'][name], 'Live changed: '+name
for name,digest in manifest['new'].items():assert sha(base/name)==digest,'Upload corrupt: '+name
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
assert store.get_official_rom_by_room_id('FNBACKGM',include_unpublished=True) is None,'Already published; review instead of overwriting'
blob=(base/'FNBACKGM.UZE').read_bytes()
UzeNetApplication._validate_uze_blob(blob)
assert UzeNetApplication._validate_uzenet_release_identity(blob,'FNBACKGM',1)
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
assert actor,'Founder account missing'
backup=base/'before';backup.mkdir(mode=0o700)
with sqlite3.connect(store.database_path) as db,sqlite3.connect(backup/'accounts.db') as target:db.backup(target)
(backup/'accounts.db').chmod(0o600)
override=Path('/etc/systemd/system/uzenet-fujinet.service.d/all-games.conf')
original=override.read_text()
assert original.count('ExecStart=/usr/bin/python3 /opt/uzenet/fujinet/adapter.py ')==1 and '--backgammon' not in original
changed='\n'.join(line+' --backgammon --backgammon-port 8093' if line.startswith('ExecStart=/usr/bin/python3 ') else line for line in original.splitlines())+'\n'
(base/'all-games.conf').write_text(changed)
paths['all-games.conf']=override
unit=base/'uzenet-backgammon.service'
unit.write_text('''[Unit]
Description=Shared Backgammon game service for UzeNet and FujiNet
After=network.target
[Service]
User=uzenet
Group=uzenet
WorkingDirectory=/opt/uzenet/backgammon
ExecStart=/usr/bin/python3 /opt/uzenet/backgammon/backgammon_service.py --bind 127.0.0.1 --port 8093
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
paths[unit.name]=Path('/etc/systemd/system')/unit.name
for name in ('backgammon_engine.py','backgammon_service.py','PROTOCOL.md','ATARI_CLIENT.md','DEPLOYMENT.md'):
    paths[name]=Path('/opt/uzenet/backgammon')/name
paths['backgammon_adapter.py']=Path('/opt/uzenet/fujinet/backgammon_adapter.py')
paths['backgammon-source-build1.tar.gz']=Path('/opt/uzenet/uzenet-site/try/backgammon-source-build1.tar.gz')
saved={}
for name,target in paths.items():
    dest=backup/name
    if target.exists():shutil.copy2(target,dest);saved[name]=dest
    else:saved[name]=None
try:
    for name,target in paths.items():
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(base/name,target);target.chmod(0o644)
    run('python3','-m','py_compile','/opt/uzenet/backgammon/backgammon_service.py','/opt/uzenet/backgammon/backgammon_engine.py','/opt/uzenet/fujinet/adapter.py','/opt/uzenet/fujinet/backgammon_adapter.py','/opt/uzenet/uzenet-browser/fujinet_gateway.py')
    run('caddy','validate','--config','/etc/caddy/Caddyfile','--adapter','caddyfile')
    run('systemctl','daemon-reload');run('systemctl','enable','--now','uzenet-backgammon')
    for attempt in range(20):
        try:
            with urlopen('http://127.0.0.1:8093/health',timeout=2) as response:assert response.status==200
            break
        except OSError:
            if attempt==19:raise
            time.sleep(.5)
    run('systemctl','restart','uzenet-fujinet','uzenet-browser')
    run('systemctl','reload','caddy');time.sleep(2)
    run('systemctl','is-active','uzenet-backgammon','uzenet-fujinet','uzenet-browser','uzenet-room','uzenet-identity','uzenet-radio','caddy')
    for port in range(8088,8093):
        with urlopen('http://127.0.0.1:%s/tables'%port,timeout=5) as response:assert response.status==200
except BaseException:
    subprocess.run(['systemctl','disable','--now','uzenet-backgammon'],capture_output=True)
    for name,target in paths.items():
        if saved[name]:shutil.copy2(saved[name],target)
        else:target.unlink(missing_ok=True)
    subprocess.run(['systemctl','daemon-reload'],capture_output=True)
    subprocess.run(['systemctl','restart','uzenet-fujinet','uzenet-browser'],capture_output=True)
    subprocess.run(['systemctl','reload','caddy'],capture_output=True)
    raise

# Publication follows healthy service deployment. Do not restore an old database
# over concurrent player activity if publication fails; retain its backup for audit.
digest=hashlib.sha256(blob).hexdigest();roms=Path('/var/lib/uzenet/roms')
target=roms/('backgammon-'+digest+'.uze')
with target.open('xb') as output:output.write(blob)
target.chmod(0o640);owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
result=store.create_official_rom(actor[0],'FNBACKGM',1,'Backgammon','Build 1',
    'Backgammon with local human/CPU play, SNES mouse controls, sound, undo, doubling and shared online human/practice tables.',
    'Choose Online play, select a table and join. Tables 1-8: two humans; 9-16: server practice. A selects/moves/confirms, B cancels, Y undoes, X offers a double, Start pauses. Submit with End turn. Direct FujiNet HTTP clients can share these tables; Atari client and public lobby registration are not yet available. Source: /try/backgammon-source-build1.tar.gz',
    'FNBACKGM.UZE',target.name,len(blob),digest,'local-deploy')
receipt={k:result[k] for k in ('id','room_rom_id','title','build','sha256','published')}
receipt['service_url']='https://uzenet.us/backgammon/'
(base/'publication.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(receipt),flush=True)
