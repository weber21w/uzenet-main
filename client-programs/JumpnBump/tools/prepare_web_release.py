from pathlib import Path
import hashlib,json,re,shutil,tarfile
r=Path('/home/ubuntu/releases/jumpnbump-build1-20261025');live=Path('/opt/uzenet/uzenet-site/try')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
m=json.loads((r/'web-manifest.json').read_text())
for n,d in m['previous'].items():assert sha(live/n)==d,'Production changed: '+n
web=r/'web';web.mkdir(exist_ok=True)
compiled=r/'web-build/cuzebox-ex/_obj_/emscripten'
shutil.copyfile(compiled/'cuzebox.wasm',web/'cuzebox-jumpnbump.wasm')
(web/'cuzebox-jumpnbump.js').write_text((compiled/'cuzebox.js').read_text().replace('cuzebox.wasm','cuzebox-jumpnbump.wasm?v=1'))
html,count=re.subn(r'src="cuzebox-authority\.js[^" ]*"','src="cuzebox-jumpnbump.js?v=1"',(live/'index.html').read_text())
assert count==1
(web/'index.html').write_text(html)
changed='cuzebox-ex/browser_firmware/src/un_endpoint.c'
with tarfile.open(live/'source.tar.gz','r:gz') as old,tarfile.open(web/'source.tar.gz','w:gz') as new:
    for item in old:
        if item.name==changed:new.add(r/'web-build'/changed,arcname=changed)
        else:new.addfile(item,old.extractfile(item) if item.isfile() else None)
meta=json.loads((live/'build.json').read_text());meta['features'].append('snapshot-game-oob-channels-v1')
meta['sha256'].update({n:sha(web/n) for n in ('cuzebox-jumpnbump.js','cuzebox-jumpnbump.wasm','source.tar.gz')})
(web/'build.json').write_text(json.dumps(meta,indent=2)+'\n')
m['candidate']={p.name:sha(p) for p in web.iterdir() if p.is_file()}
(r/'web-manifest.json').write_text(json.dumps(m,indent=2)+'\n')
# Candidate assets have new names and do not change the current entry page.
for name in ('cuzebox-jumpnbump.js','cuzebox-jumpnbump.wasm'):
    assert not (live/name).exists();shutil.copyfile(web/name,live/name);(live/name).chmod(0o644)
(live/'jumpnbump-candidate.html').write_text(html)
(live/'jumpnbump-candidate.html').chmod(0o644)
print('Candidate ready at /try/jumpnbump-candidate.html; current /try/ unchanged.')
