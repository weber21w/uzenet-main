import hashlib,json,os,platform,shutil,subprocess
from pathlib import Path
def command(*args):
 r=subprocess.run(args,text=True,capture_output=True,timeout=20);return r.stdout.strip()
services={}
for name in ('uzenet-room','uzenet-identity','uzenet-api','uzenet-radio','uzenet-unos','uzenet-browser','uzenet-web','caddy'):
 raw=command('systemctl','show',name,'-p','Id','-p','ActiveState','-p','SubState','-p','FragmentPath','-p','User','-p','Group','-p','WorkingDirectory','-p','MemoryCurrent','-p','MainPID')
 services[name]=dict(line.split('=',1) for line in raw.splitlines() if '=' in line)
 pid=services[name].get('MainPID','0')
 if pid.isdigit() and int(pid)>0:
  try:services[name]['executable']=os.readlink('/proc/'+pid+'/exe')
  except OSError:pass
roots=[]
for base in (Path('/home/ubuntu/releases'),Path('/home/ubuntu/uzenet-master'),Path('/opt/uzenet')):
 if not base.exists():continue
 found=command('find',str(base),'-maxdepth','5','-name','uzenet-room-server.c','-type','f')
 for name in found.splitlines():
  path=Path(name);roots.append(dict(root=str(path.parent.parent),room_sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
metadata={}
for name in ('/run/uzenet/room.sock','/var/lib/uzenet/accounts.db','/opt/uzenet/uzenet-api/account_store.py','/usr/local/bin/uzenet-room-server','/usr/local/bin/uzenet-identity-server'):
 p=Path(name)
 if p.exists():
  stat=p.stat();metadata[name]=dict(uid=stat.st_uid,gid=stat.st_gid,mode=oct(stat.st_mode&0o777),size=stat.st_size)
  if p.suffix=='.py' or name.startswith('/usr/local/bin/'):metadata[name]['sha256']=hashlib.sha256(p.read_bytes()).hexdigest()
site_roots=[]
p=Path('/etc/caddy/Caddyfile')
if p.exists():
 import re
 for line in p.read_text().splitlines():
  match=re.match(r'\s*root\s+\*\s+(/[^\s]+)\s*$',line)
  if match:site_roots.append(match.group(1))
print(json.dumps(dict(host=platform.node(),architecture=platform.machine(),os=platform.freedesktop_os_release().get('PRETTY_NAME'),services=services,source_roots=roots,paths=metadata,site_roots=site_roots,node=command('node','--version'),python=command('python3','--version'),disk=shutil.disk_usage('/')._asdict()),indent=2))
