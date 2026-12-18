"""Build persistent-room candidates against the currently deployed sources."""
from pathlib import Path
import hashlib,json,shutil,subprocess,tarfile,os,re
r=Path('/home/ubuntu/releases/zombienator-live-20261025');r.mkdir(exist_ok=True)
live=Path('/opt/uzenet/uzenet-site/try');bridge=Path('/opt/uzenet/uzenet-browser')
fw=Path('/home/ubuntu/builds/zombienator-fix/uzenet-master/custom-firmware')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
assert not (r/'manifest.json').exists()
targets=[live/n for n in ('index.html','source.tar.gz','build.json')]+[Path('/usr/local/bin/uzenet-room-server')]+[bridge/n for n in ('packet_gateway.py','endpoint.so','native_gateway.c','packet-frontend')]
m={'previous':{str(p):sha(p) for p in targets}}
assert m['previous']['/usr/local/bin/uzenet-room-server']=='6c943a43bea25a8874ccc56255594cf2f40f1e562bab04ea6eff37c2eefe52d6'
base=Path('/home/ubuntu/releases/puzzle-latency-20261025/candidate')
for name in ('uzenet-room','uzenet-identity','uzenet-audit'):shutil.copytree(base/name,r/name,dirs_exist_ok=True)
for name in ('src','include','server'):shutil.copytree(fw/name,r/'custom-firmware'/name,dirs_exist_ok=True)
shutil.copytree(bridge,r/'uzenet-browser',dirs_exist_ok=True)
for name in ('packet_gateway.py','native_gateway.c','native_gateway.h','endpoint.c','Makefile'):
 shutil.copy2(fw.parent/'uzenet-browser'/name,r/'uzenet-browser'/name)
with tarfile.open(live/'source.tar.gz') as t:
 for v in t.getmembers():assert (r/'web-source'/v.name).resolve().is_relative_to((r/'web-source').resolve()) and not v.issym() and not v.islnk()
 t.extractall(r/'web-source')
src=r/'web-source/cuzebox-ex'
for folder in ('include','src'):
 for p in (src/'browser_firmware'/folder).glob('*'):
  if (fw/folder/p.name).is_file():shutil.copy2(fw/folder/p.name,p)
def run(cmd,cwd,log,env=None):
 with (r/log).open('w') as f:subprocess.run(cmd,cwd=cwd,env=env,stdout=f,stderr=subprocess.STDOUT,check=True)
run(['gcc','-O2','-Wall','-Wextra','-Werror','-pthread','-o',str(r/'room-candidate'),'uzenet-room-server.c','../uzenet-identity/uzenet-identity-client.c','../uzenet-audit/native.c','-lssl','-lcrypto'],r/'uzenet-room','room-build.log')
run(['make','-B','all'],r/'uzenet-browser','endpoint-build.log')
env={**os.environ,'PATH':'/home/ubuntu/releases/radio-recovery-20261024/emsdk/upstream/emscripten:'+os.environ['PATH']}
run(['make','-j2','TSYS=emscripten'],src,'web-build.log',env)
web=r/'web';web.mkdir(exist_ok=True);compiled=src/'_obj_/emscripten'
shutil.copy2(compiled/'cuzebox.wasm',web/'cuzebox-live.wasm')
(web/'cuzebox-live.js').write_text((compiled/'cuzebox.js').read_text().replace('cuzebox.wasm','cuzebox-live.wasm?v=1'))
html,n=re.subn(r'src="cuzebox[^" /]*\.js[^" ]*"','src="cuzebox-live.js?v=1"',(live/'index.html').read_text());assert n==1
(web/'index.html').write_text(html)
with tarfile.open(live/'source.tar.gz') as old,tarfile.open(web/'source.tar.gz','w:gz') as new:
 for v in old:
  if v.name.startswith('cuzebox-ex/browser_firmware/') or v.name in ('uzenet-browser/packet_gateway.py','uzenet-browser/native_gateway.c'):continue
  new.addfile(v,old.extractfile(v) if v.isfile() else None)
 new.add(src/'browser_firmware',arcname='cuzebox-ex/browser_firmware')
 for n in ('packet_gateway.py','native_gateway.c'):new.add(r/'uzenet-browser'/n,arcname='uzenet-browser/'+n)
meta=json.loads((live/'build.json').read_text());meta['features'].append('persistent-live-room-profile11-v1')
meta['sha256'].update({n:sha(web/n) for n in ('cuzebox-live.js','cuzebox-live.wasm','source.tar.gz')})
(web/'build.json').write_text(json.dumps(meta,indent=2)+'\n')
candidates=[web/p.name for p in targets[:3]]+[r/'room-candidate']+[r/'uzenet-browser'/p.name for p in targets[4:]]
m['candidates']={str(p):{'file':str(c),'sha256':sha(c)} for p,c in zip(targets,candidates)}
for n in ('cuzebox-live.js','cuzebox-live.wasm'):m['candidates'][str(live/n)]={'file':str(web/n),'sha256':sha(web/n)}
(r/'manifest.json').write_text(json.dumps(m,indent=2)+'\n');print('Built candidates; production unchanged.')
