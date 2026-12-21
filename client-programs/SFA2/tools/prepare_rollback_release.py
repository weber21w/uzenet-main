"""Stage source and verification inputs; never change the live release."""
import hashlib,json,tarfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];NET=ROOT.parents[2]/'uzenet-master'
OUT=ROOT/'build/rollback-release';OUT.mkdir(exist_ok=True)
files=[]
for part in ('src','include'):
    files.extend((NET/'custom-firmware'/part).glob('*.[ch]'))
files += [NET/'custom-firmware/client/un_minimal.h',NET/'custom-firmware/PROTOCOL_V4.md',
          NET/'custom-firmware/tests/test_endpoint.c',NET/'custom-firmware/tests/relay_crypto.c',
          NET/'uzenet-browser/endpoint.c']
manifest={}
with tarfile.open(OUT/'endpoint-source.tar.gz','w:gz') as archive:
    for path in sorted(files):
        name=str(path.relative_to(NET)).replace('\\','/')
        archive.add(path,arcname=name);manifest[name]=hashlib.sha256(path.read_bytes()).hexdigest()
(OUT/'endpoint-source.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(OUT/'endpoint-source.tar.gz')
