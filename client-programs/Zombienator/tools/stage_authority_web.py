"""Stage the browser stream extension on the current published emulator sources."""
from pathlib import Path
import hashlib,json,re,shutil,tarfile
r=Path('/home/ubuntu/releases/zombienator-authority-20261025');live=Path('/opt/uzenet/uzenet-site/try')
web=r/'web';web.mkdir(exist_ok=True)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('index.html','source.tar.gz','build.json')
assert not (r/'web-manifest.json').exists()
m={'previous':{n:sha(live/n) for n in names}}
compiled=r/'web-build/cuzebox-ex/_obj_/emscripten'
shutil.copyfile(compiled/'cuzebox.wasm',web/'cuzebox-authority.wasm')
(web/'cuzebox-authority.js').write_text((compiled/'cuzebox.js').read_text().replace('cuzebox.wasm','cuzebox-authority.wasm?v=1'))
html,count=re.subn(r'src="cuzebox-rollback4\.js[^" ]*"','src="cuzebox-authority.js?v=1"',(live/'index.html').read_text())
assert count==1
(web/'index.html').write_text(html)
changed=('include/un_endpoint.h','src/un_endpoint.c','src/un_client.c','src/un_direct.c')
with tarfile.open(live/'source.tar.gz','r:gz') as old,tarfile.open(web/'source.tar.gz','w:gz') as new:
 for item in old:
  if item.name in ['cuzebox-ex/browser_firmware/'+n for n in changed]:new.add(r/'web-build'/item.name,arcname=item.name)
  else:new.addfile(item,old.extractfile(item) if item.isfile() else None)
meta=json.loads((live/'build.json').read_text());meta['features'].append('independent-input-stream-v1')
meta['sha256'].update({n:sha(web/n) for n in ('cuzebox-authority.js','cuzebox-authority.wasm','source.tar.gz')})
(web/'build.json').write_text(json.dumps(meta,indent=2)+'\n')
m['candidate']={p.name:sha(p) for p in web.iterdir() if p.is_file()}
(r/'web-manifest.json').write_text(json.dumps(m,indent=2)+'\n')
print(json.dumps(m,indent=2))
