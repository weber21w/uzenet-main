"""Publish the browser display-name adapter; no service restart required."""
from pathlib import Path
import hashlib,json,os,re,shutil,tarfile
r=Path(__file__).resolve().parent;live=Path('/opt/uzenet/uzenet-site/try');web=r/'web-names';web.mkdir(exist_ok=True)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
files=['index.html','cuzebox.js','cuzebox.wasm','source.tar.gz','build.json','uzenet.js']
previous={n:sha(live/n) for n in files}
deployed=json.loads((r/'web-deployment.json').read_text())
for n in files[:-1]:assert previous[n]==deployed[str(live/n)],'Live web changed: '+n
src=r/'web-source/cuzebox-ex';compiled=src/'_obj_/emscripten';tag='mb-ready-names-3'
shutil.copy2(compiled/'cuzebox.wasm',web/'cuzebox.wasm')
(web/'cuzebox.js').write_text((compiled/'cuzebox.js').read_text().replace('cuzebox.wasm','cuzebox.wasm?v='+tag))
html=(live/'index.html').read_text()
for name in ('cuzebox.js','uzenet.js'):
    html,n=re.subn(r'src=["\x27]?'+re.escape(name)+r'(?:\?[^"\x27>\s]+)?["\x27]?', 'src="'+name+'?v='+tag+'"',html)
    assert n==1,(name,n)
(web/'index.html').write_text(html)
js=(live/'uzenet.js').read_text();needle="if (info.status === 'connected') {"
assert js.count(needle)==1 and 'Module.uzenetPlayerName =' not in js
js=js.replace(needle,needle+"\n            Module.uzenetPlayerName = String(info.player || '');")
(web/'uzenet.js').write_text(js)
paths=['cuzebox-ex/browser_endpoint.c','uzenet-browser/browser_endpoint.c']
with tarfile.open(live/'source.tar.gz') as old,tarfile.open(web/'source.tar.gz','w:gz') as new:
    for member in old:
        if member.name in paths:continue
        new.addfile(member,old.extractfile(member) if member.isfile() else None)
    for name in paths:new.add(src/'browser_endpoint.c',arcname=name)
    new.add(web/'uzenet.js',arcname='uzenet-site/try/uzenet.js')
meta=json.loads((live/'build.json').read_text());meta['features'].append('browser-profile-display-name-v1')
meta['sha256']={n:sha(web/n) for n in ('cuzebox.js','cuzebox.wasm','source.tar.gz','uzenet.js')}
(web/'build.json').write_text(json.dumps(meta,indent=2)+'\n')
backup=r/'name-backup';assert not backup.exists();backup.mkdir(mode=0o700)
for n in files:assert sha(live/n)==previous[n];shutil.copy2(live/n,backup/n)
def replace(a,b):
    tmp=b.with_name(b.name+'.names-new');shutil.copy2(a,tmp);st=b.stat()
    os.chown(tmp,st.st_uid,st.st_gid);tmp.chmod(st.st_mode);os.replace(tmp,b)
try:
    for n in files:replace(web/n,live/n)
except BaseException:
    for n in files:replace(backup/n,live/n)
    raise
(r/'name-deployment.json').write_text(json.dumps({'previous':previous,'current':{n:sha(live/n) for n in files}},indent=2)+'\n')
print('Browser display names deployed; no service restart.')
