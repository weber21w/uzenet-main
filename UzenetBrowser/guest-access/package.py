#!/usr/bin/env python3
from pathlib import Path
import gzip,hashlib,io,json,shutil,tarfile
ROOT=Path(__file__).resolve().parent
PROJECT=ROOT.parent
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
payload=ROOT/'payload-v2';payload.mkdir(exist_ok=False)
for name in ('deploy.py','manifest.json','test_guests.py'):shutil.copy2(ROOT/name,payload/name)
shutil.copytree(ROOT/'staged',payload/'staged')
old=json.loads((PROJECT/'deployment/last-deployment.json').read_text())['frontend_assets_sha256']
(payload/'old-frontend.json').write_text(json.dumps(old,indent=2)+'\n')
frontend=payload/'frontend';frontend.mkdir()
manifest=json.loads((PROJECT/'web-preview/frontend/manifest.json').read_text())
for name,digest in manifest['public_files'].items():
    path=PROJECT/'web-preview/frontend'/name;assert sha(path)==digest;shutil.copy2(path,frontend/name)
shutil.copy2(PROJECT/'web-preview/frontend/manifest.json',frontend/'manifest.json')
source=payload/'source';source.mkdir()
members={
    'gateway/bridge.py':ROOT/'staged/bridge.py',
    'gateway/guests.py':ROOT/'staged/guests.py',
    'prepare.py':ROOT/'prepare.py','deploy.py':ROOT/'deploy.py',
    'test_guests.py':ROOT/'test_guests.py','README.md':ROOT/'README.md',
    'LICENSE':PROJECT/'sdk/COPYING',
    'frontend-source.tar.gz':frontend/'frontend-source.tar.gz',
    'frontend-manifest.json':frontend/'manifest.json',
    'test_browser_e2e.cjs':PROJECT/'web-preview/test_browser_e2e.cjs',
    'test_bridge_e2e.py':PROJECT/'web-preview/test_bridge_e2e.py',
}
buffer=io.BytesIO()
with tarfile.open(fileobj=buffer,mode='w') as archive:
    for name,path in members.items():
        assert path.is_file() and not path.is_symlink();blob=path.read_bytes()
        member=tarfile.TarInfo(name);member.size=len(blob);member.mode=0o644;archive.addfile(member,io.BytesIO(blob))
(source/'source.tar.gz').write_bytes(gzip.compress(buffer.getvalue(),mtime=0))
(source/'README.txt').write_text('Website browser guest access, 2026-12-15.\n\n'+(ROOT/'README.md').read_text())
metadata={'release':'uzenet-browser-guests-20261215','rom_unchanged':True,'sha256':{name:sha(source/name) for name in ('source.tar.gz','README.txt')}}
(source/'release.json').write_text(json.dumps(metadata,indent=2)+'\n')
(source/'SHA256SUMS.txt').write_text(''.join(sha(source/name)+'  '+name+'\n' for name in ('source.tar.gz','README.txt','release.json')))
with tarfile.open(ROOT/'deployment.tar.gz','w:gz') as archive:
    for path in payload.rglob('*'):
        if path.is_file():archive.add(path,arcname='guest-access/'+str(path.relative_to(payload)),recursive=False)
print(json.dumps({'payload_sha256':sha(ROOT/'deployment.tar.gz'),'source_sha256':sha(source/'source.tar.gz')}))
