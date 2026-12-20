"""Stage the snapshot ordering fix on top of the current browser release."""
from pathlib import Path
import hashlib,json,re,shutil,tarfile,zipfile
r=Path('/home/ubuntu/releases/rcf1-gp-sync-20261024')
live=Path('/opt/uzenet/uzenet-site/try');web=r/'web';web.mkdir(exist_ok=True)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('index.html','cuzebox.js','cuzebox.wasm','source.tar.gz','build.json','uzenet.js','library.js','audio.js')
assert not (r/'web-manifest.json').exists(),'Do not overwrite release baseline'
manifest={'previous':{n:sha(live/n) for n in names}}
for n in names:shutil.copy2(live/n,web/n)
compiled=r/'web-build/cuzebox-ex/_obj_/emscripten'
shutil.copyfile(compiled/'cuzebox.wasm',web/'cuzebox.wasm')
js=(compiled/'cuzebox.js').read_text();assert 'cuzebox.wasm' in js
(web/'cuzebox.js').write_text(js.replace('cuzebox.wasm','cuzebox.wasm?v=rcf1-gp-sync-12'))
html=(web/'index.html').read_text()
html,count=re.subn(r'src=(?:"cuzebox\.js[^\"]*"|cuzebox\.js[^ >]*)', 'src="cuzebox.js?v=rcf1-gp-sync-12"',html)
assert count==1,count
(web/'index.html').write_text(html)
with tarfile.open(live/'source.tar.gz','r:gz') as old,tarfile.open(web/'source.tar.gz','w:gz') as new:
 for item in old:
  if item.name=='cuzebox-ex/browser_firmware/src/un_endpoint.c':
   new.add(r/'source/uzenet-master/custom-firmware/src/un_endpoint.c',arcname=item.name)
  else:new.addfile(item,old.extractfile(item) if item.isfile() else None)
meta=json.loads((web/'build.json').read_text())
meta['features'].append('snapshot-future-epoch-v1')
meta.setdefault('sha256',{}).update({n:sha(web/n) for n in ('cuzebox.js','cuzebox.wasm','source.tar.gz')})
(web/'build.json').write_text(json.dumps(meta,indent=2)+'\n')
manifest['candidate']={n:sha(web/n) for n in names}
(r/'web-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('Browser candidate staged; production untouched.')
