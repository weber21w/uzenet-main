"""Run on uzenet.us in a new release directory; prepare candidates only."""
from pathlib import Path
import hashlib,json,shutil,subprocess,tarfile,os
r=Path(__file__).resolve().parent;live=Path('/opt/uzenet/uzenet-site/try')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
targets=[live/n for n in ('index.html','cuzebox.js','cuzebox.wasm','source.tar.gz','build.json')]+[Path('/usr/local/bin/uzenet-room-server'),Path('/opt/uzenet/uzenet-browser/packet_gateway.py'),Path('/opt/uzenet/uzenet-browser/endpoint.so')]
manifest={'previous':{str(p):sha(p) for p in targets}}
assert manifest['previous']['/usr/local/bin/uzenet-room-server']=='5e177843d3e61a321093c1527abc27f32c66ac478490f4367460866970f2ef78','Rebase against the new live Room first'
base=r/'server-base'
shutil.copytree('/home/ubuntu/releases/joust-build1-20261024/server-base',base)
fw=r/'custom-firmware'
for folder in ('include','src','server'):
    shutil.copytree(fw/folder,base/'custom-firmware'/folder,dirs_exist_ok=True)
with tarfile.open(live/'source.tar.gz') as t:
    # Published source archive; extract into a dedicated release directory.
    for member in t.getmembers():
        dest=(r/'web-source'/member.name).resolve()
        assert dest.is_relative_to((r/'web-source').resolve()) and not member.issym() and not member.islnk()
    t.extractall(r/'web-source')
websrc=r/'web-source/cuzebox-ex'
for folder in ('include','src'):
    for p in (websrc/'browser_firmware'/folder).glob('*'):
        source=fw/folder/p.name
        if source.is_file():shutil.copy2(source,p)
def run(cmd,cwd,log,env=None):
    with (r/log).open('w') as f:subprocess.run(cmd,cwd=cwd,env=env,stdout=f,stderr=subprocess.STDOUT,check=True)
room=base/'uzenet-room'
run(['gcc','-O2','-Wall','-Wextra','-pthread','-o',str(r/'room-candidate'),'uzenet-room-server.c','../uzenet-identity/uzenet-identity-client.c','../uzenet-audit/native.c','-lssl','-lcrypto'],room,'server-build.log')
run(['make','endpoint.so'],r/'uzenet-browser','endpoint-build.log')
env=os.environ.copy();emsdk=Path('/home/ubuntu/releases/radio-recovery-20261024/emsdk')
env['PATH']=str(emsdk/'upstream/emscripten')+':'+env['PATH']
run(['make','-j2','TSYS=emscripten'],websrc,'web-build.log',env)
web=r/'web';shutil.copytree(live,web,ignore=shutil.ignore_patterns('source.tar.gz'))
compiled=websrc/'_obj_/emscripten'
shutil.copy2(compiled/'cuzebox.wasm',web/'cuzebox.wasm')
(web/'cuzebox.js').write_text((compiled/'cuzebox.js').read_text().replace('cuzebox.wasm','cuzebox.wasm?v=mb-ready-3'))
import re
html=(live/'index.html').read_text()
html,n=re.subn(r'src=["\x27]?cuzebox\.js(?:\?[^"\x27>\s]+)?["\x27]?', 'src="cuzebox.js?v=mb-ready-3"',html)
assert n==1
(web/'index.html').write_text(html)
with tarfile.open(live/'source.tar.gz') as old,tarfile.open(web/'source.tar.gz','w:gz') as new:
    for member in old:
        if member.name.startswith('cuzebox-ex/browser_firmware/'):continue
        if member.name=='uzenet-browser/packet_gateway.py':continue
        new.addfile(member,old.extractfile(member) if member.isfile() else None)
    new.add(websrc/'browser_firmware',arcname='cuzebox-ex/browser_firmware')
    new.add(r/'uzenet-browser/packet_gateway.py',arcname='uzenet-browser/packet_gateway.py')
meta=json.loads((web/'build.json').read_text());meta['features'].append('ready-lockstep-profile10-v1')
meta['sha256']={n:sha(web/n) for n in ('cuzebox.js','cuzebox.wasm','source.tar.gz')}
(web/'build.json').write_text(json.dumps(meta,indent=2)+'\n')
candidates=[web/p.name for p in targets[:5]]+[r/'room-candidate',r/'uzenet-browser/packet_gateway.py',r/'uzenet-browser/endpoint.so']
manifest['candidates']={str(p):{'file':str(c),'sha256':sha(c)} for p,c in zip(targets,candidates)}
(r/'web-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('Candidates built; no live files changed.')
