from pathlib import Path
import hashlib,json,shutil,os,subprocess,sys
r=Path('/home/ubuntu/releases/zombienator-live-20261025');m=json.loads((r/'manifest.json').read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
mode=sys.argv[1];assert mode in ('backend','web')
selected={p:v for p,v in m['candidates'].items() if ('/try/' in p)==(mode=='web')}
assert not (r/(mode+'-deployed.json')).exists()
for name,v in selected.items():
 p=Path(name);assert sha(Path(v['file']))==v['sha256']
 if name in m['previous']:assert sha(p)==m['previous'][name],name+' changed; rebase required'
 else:assert not p.exists()
backup=r/(mode+'-backup');backup.mkdir()
for name,v in selected.items():
 p=Path(name)
 if p.exists():shutil.copy2(p,backup/p.name)
 tmp=p.with_name(p.name+'.live-new');shutil.copyfile(v['file'],tmp)
 stat=p.stat() if p.exists() else p.parent.stat()
 os.chown(tmp,stat.st_uid,stat.st_gid);os.chmod(tmp,0o755 if p.name=='uzenet-room-server' else 0o644)
 os.replace(tmp,p)
if mode=='backend':
 subprocess.run(['systemctl','restart','uzenet-room','uzenet-browser'],check=True)
 for service in ('uzenet-room','uzenet-browser','uzenet-packets'):subprocess.run(['systemctl','is-active','--quiet',service],check=True)
(r/(mode+'-deployed.json')).write_text(json.dumps(selected,indent=2)+'\n')
print(mode+' deployed and verified')
