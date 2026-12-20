from pathlib import Path
import hashlib,json,tarfile,os,shutil
r=Path('/home/ubuntu/releases/zombienator-live-20261025');bridge=Path('/opt/uzenet/uzenet-browser');web=r/'web'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
m=json.loads((r/'manifest.json').read_text());assert not (r/'frontend-deployed.json').exists()
b=r/'frontend-backup';b.mkdir()
for n in ('native_gateway.c','packet-frontend'):
 p=bridge/n;c=r/'uzenet-browser'/n;m['previous'][str(p)]=sha(p)
 m['candidates'][str(p)]={'file':str(c),'sha256':sha(c)}
 shutil.copy2(p,b/n);tmp=p.with_name(n+'.live-new');shutil.copyfile(c,tmp);st=p.stat();os.chown(tmp,st.st_uid,st.st_gid);os.chmod(tmp,0o755 if n=='packet-frontend' else 0o644);os.replace(tmp,p)
with tarfile.open(web/'source.tar.gz') as old,tarfile.open(web/'source.new.tar.gz','w:gz') as new:
 for v in old:
  if v.name=='uzenet-browser/native_gateway.c':continue
  new.addfile(v,old.extractfile(v) if v.isfile() else None)
 new.add(r/'uzenet-browser/native_gateway.c',arcname='uzenet-browser/native_gateway.c')
os.replace(web/'source.new.tar.gz',web/'source.tar.gz')
meta=json.loads((web/'build.json').read_text());meta['sha256']['source.tar.gz']=sha(web/'source.tar.gz');(web/'build.json').write_text(json.dumps(meta,indent=2)+'\n')
for n in ('source.tar.gz','build.json'):m['candidates']['/opt/uzenet/uzenet-site/try/'+n]['sha256']=sha(web/n)
(r/'manifest.json').write_text(json.dumps(m,indent=2)+'\n');(r/'frontend-deployed.json').write_text(json.dumps({n:sha(bridge/n) for n in ('native_gateway.c','packet-frontend')},indent=2)+'\n')
print('Native browser gateway installed; included in the pending service start.')
