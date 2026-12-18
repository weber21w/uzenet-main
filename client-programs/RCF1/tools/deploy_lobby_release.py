"""Deploy the reviewed lobby release with hash guards and rollback."""
from pathlib import Path
import hashlib,json,os,shutil,subprocess,sys

r=Path('/home/ubuntu/releases/rcf1-lobby-20261024')
m=json.loads((r/'web-manifest.json').read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
live=Path('/opt/uzenet/uzenet-site/try')
targets={str(live/name):r/'web'/name for name in ('index.html','cuzebox.js','cuzebox.wasm','source.tar.gz','build.json')}
targets.update({
 '/usr/local/bin/uzenet-room-server':r/'production-base/uzenet-room/room-lobby',
 '/opt/uzenet/uzenet-browser/packet_gateway.py':r/'source/uzenet-master/uzenet-browser/packet_gateway.py',
 '/opt/uzenet/uzenet-browser/endpoint.so':r/'source/uzenet-master/uzenet-browser/endpoint.so'})
backup=r/'deployment-backup'
def run(*args):subprocess.run(args,check=True,timeout=120)
def replace(source,target):
 temp=target.with_name(target.name+'.rcf1-new')
 shutil.copy2(source,temp);st=target.stat()
 os.chown(temp,st.st_uid,st.st_gid);temp.chmod(st.st_mode);os.replace(temp,target)
if '--rollback' in sys.argv:
 assert backup.is_dir()
 for i,name in enumerate(targets):replace(backup/str(i),Path(name))
 run('systemctl','restart','uzenet-room','uzenet-browser')
 print('Restored previous Room/browser release.');raise SystemExit
assert not backup.exists(),'Deployment already attempted; inspect existing backup.'
assert m['previous']['/usr/local/bin/uzenet-room-server']=='2dc5881002540d757212032fdab92bfc63d8ebce32bd712786095b2100a0cfe5'
for name in targets:
 p=Path(name);key=name if name in m['previous'] else p.name
 assert sha(p)==m['previous'][key], 'Live file changed: '+name
for name,digest in m['candidate'].items():assert sha(r/'web'/name)==digest
backup.mkdir(mode=0o700)
for i,name in enumerate(targets):shutil.copy2(name,backup/str(i))
try:
 for name,source in targets.items():replace(source,Path(name))
 run('systemctl','restart','uzenet-room','uzenet-browser')
 run('systemctl','is-active','uzenet-room','uzenet-browser')
 run('curl','--fail','--silent','--output','/dev/null','https://uzenet.us/api/config')
 dest=Path('/opt/uzenet/uzenet-site/downloads/rcf1-lobby-1')
 assert not dest.exists();shutil.copytree(r/'downloads',dest)
 for p in dest.rglob('*'):p.chmod(0o755 if p.is_dir() else 0o644)
 dest.chmod(0o755)
except BaseException:
 for i,name in enumerate(targets):replace(backup/str(i),Path(name))
 subprocess.run(['systemctl','restart','uzenet-room','uzenet-browser'],timeout=120)
 raise
(r/'deployment.json').write_text(json.dumps({name:sha(Path(name)) for name in targets},indent=2)+'\n')
print('Room/browser/module downloads deployed; ROM catalog publication follows live validation.')
