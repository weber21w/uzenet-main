"""Install the tested browser bundle; leave services and physical modules untouched."""
from pathlib import Path
import hashlib,json,os,shutil
r=Path('/home/ubuntu/releases/zombienator-authority-20261025');live=Path('/opt/uzenet/uzenet-site/try')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
m=json.loads((r/'web-manifest.json').read_text())
checks=json.loads((r/'web-validation.json').read_text());assert checks['firmware_suites_passed']
for count in (2,4):
 c=json.loads((r/('browser-'+str(count)+'.json')).read_text());assert c['passed'] and c['players']==count and c['candidate_browser'] and c['remote_players_seen'] and c['players_moved']==count
assert checks['wasm_sha256']==m['candidate']['cuzebox-authority.wasm']
for n,d in m['previous'].items():assert sha(live/n)==d,(n,'production changed')
for n,d in m['candidate'].items():assert sha(r/'web'/n)==d
backup=r/'web-backup';backup.mkdir()
for n in m['previous']:shutil.copy2(live/n,backup/n)
for n in ('cuzebox-authority.js','cuzebox-authority.wasm'):assert not (live/n).exists()
try:
 for n in ('cuzebox-authority.js','cuzebox-authority.wasm','source.tar.gz','build.json','index.html'):
  tmp=live/(n+'.authority-new');shutil.copyfile(r/'web'/n,tmp);tmp.chmod(0o644);tmp.replace(live/n)
except BaseException:
 for n in m['previous']:shutil.copy2(backup/n,live/n)
 raise
(r/'web-deployed.json').write_text(json.dumps(m['candidate'],indent=2)+'\n')
print('Published tested browser stream extension; no service restart or device flashing.')
