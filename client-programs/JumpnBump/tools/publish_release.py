"""Run on uzenet.us after the live candidate test; preserve concurrent changes."""
from pathlib import Path
import hashlib,json,os,shutil,sqlite3,sys
r=Path('/home/ubuntu/releases/jumpnbump-build1-20261025')
live=Path('/opt/uzenet/uzenet-site/try')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
m=json.loads((r/'web-manifest.json').read_text())
for name,digest in m['previous'].items():assert sha(live/name)==digest,'Production changed: '+name
for name,digest in m['candidate'].items():assert sha(r/'web'/name)==digest
for name in ('cuzebox-jumpnbump.js','cuzebox-jumpnbump.wasm'):assert sha(live/name)==m['candidate'][name]
for name,digest in json.loads((r/'payload-manifest.json').read_text()).items():assert sha(r/name)==digest
assert json.loads((r/'live-release.json').read_text())['passed']
blob=(r/'JUMPNBMP.UZE').read_bytes()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'JNBBOT01',1)
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
assert not store.get_official_rom_by_room_id('JNBBOT01',include_unpublished=True)
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
 assert actor
 backup=r/'accounts-before.db';assert not backup.exists()
 with sqlite3.connect(backup) as dest:db.backup(dest)
 backup.chmod(0o600)
backups=r/'web-before';backups.mkdir()
for name in m['previous']:shutil.copy2(live/name,backups/name)
downloads=live.parent/'downloads/jumpnbump-1'
assert not downloads.exists()
roms=Path('/var/lib/uzenet/roms');digest=hashlib.sha256(blob).hexdigest()
target=roms/('jumpnbump-'+digest+'.uze');assert not target.exists()
def replace(source,target):
 tmp=target.with_name(target.name+'.jumpnbump-tmp')
 assert not tmp.exists()
 shutil.copyfile(source,tmp)
 stat=target.stat();os.chown(tmp,stat.st_uid,stat.st_gid);tmp.chmod(stat.st_mode & 0o777)
 os.replace(tmp,target)
result=None;changed=[]
try:
 shutil.copytree(r/'downloads',downloads)
 downloads.chmod(0o755)
 for file in downloads.iterdir():file.chmod(0o644)
 with target.open('xb') as f:f.write(blob)
 target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
 for name in ('source.tar.gz','build.json','index.html'):
  assert sha(live/name)==m['previous'][name],'Production changed: '+name
  replace(r/'web'/name,live/name);changed.append(name)
 result=store.create_official_rom(actor[0],'JNBBOT01',1,"Jump'n Bump",'2026-10-25 build 1',
  'Four-rabbit platform combat. Start alone from the UzeNet waiting area with bots filling empty seats; up to four humans can join. Requires SPI RAM.',
  'Host presses START in the waiting area. Late humans take over bots after a brief shared pause, preserving the current match and scores. Host-authoritative simulation. Browser endpoint updated; hardware needs the matching firmware at /downloads/jumpnbump-1/esp8266-uzebox-pa7.zip (WROOM-02 application-only). Physical hardware is untested. Active disconnect freezes the match; reset to reconnect. Source: /downloads/jumpnbump-1/source.tar.gz. Local four-human and live browser solo/late-join tests passed.',
  'JUMPNBMP.UZE',target.name,len(blob),digest,'local-deploy')
 (r/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
 (r/'deployment.json').write_text(json.dumps({'rom_sha256':digest,'web':m['candidate'],'catalog':result},indent=2)+'\n')
except BaseException:
 if result:store.set_official_rom_published(actor[0],result['id'],False,'local-deploy-rollback')
 for name in reversed(changed):
  if sha(live/name)==m['candidate'][name]:replace(backups/name,live/name)
 raise
print(json.dumps({'published_id':result['id'],'sha256':digest,'browser':'https://uzenet.us/try/'}))
