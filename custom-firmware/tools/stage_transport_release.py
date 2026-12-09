"""Stage public firmware/browser sources; exclude SDK, build caches and provisioning."""
from pathlib import Path
import hashlib,json,tarfile
root=Path(__file__).resolve().parents[1]
out=root/'build/stream-expansion';out.mkdir(parents=True,exist_ok=True)
suffixes={'.c','.h','.inc','.S','.s','.py','.md','.json','.defaults','.lock'}
files=set()
for folder in ('include','src','client','firmware','tests','tools','server'):
    files.update(p for p in (root/folder).rglob('*') if p.is_file() and
                 (p.suffix in suffixes or p.name in ('Makefile','Kconfig')))
files.update(root.glob('*.md'))
for name in ('upstream.lock.json','upstream.c3.lock.json'):
    if (root/name).is_file():files.add(root/name)
browser=root.parent/'uzenet-browser'
files.update(p for p in browser.glob('*') if p.is_file() and
             (p.suffix in suffixes or p.name=='Makefile'))
manifest={p.relative_to(root.parent).as_posix():hashlib.sha256(p.read_bytes()).hexdigest()
          for p in sorted(files)}
with tarfile.open(out/'source.tar.gz','w:gz') as archive:
    for p in sorted(files):archive.add(p,arcname=p.relative_to(root.parent).as_posix(),recursive=False)
(out/'source-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('Staged',len(files),'public source/configuration files:',out/'source.tar.gz')
