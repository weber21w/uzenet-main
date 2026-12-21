"""Verify public catalog visibility and byte-for-byte release downloads."""
from pathlib import Path
import argparse,hashlib,json,urllib.request

p=argparse.ArgumentParser();p.add_argument('--stage',type=Path,
    default=Path(__file__).resolve().parents[1]/'build/publication-20261028-build19-final')
stage=p.parse_args().stage
m=json.loads((stage/'manifest.json').read_text())
def fetch(path):
    with urllib.request.urlopen('https://uzenet.us'+path,timeout=40) as r:return r.read()
catalog=json.loads(fetch('/api/roms'))
def entries(obj):
    if isinstance(obj,dict):
        yield obj
        for v in obj.values():yield from entries(v)
    elif isinstance(obj,list):
        for v in obj:yield from entries(v)
matches=[x for x in entries(catalog) if x.get('room_rom_id')=='BARBNET1']
assert matches,'Not visible in public catalog'
assert any(x.get('build')==m['build'] and x.get('sha256')==m['sha256'] for x in matches),'Catalog has not selected this release'
rom=fetch('/api/roms/29/download')
assert len(rom)==m['bytes'] and hashlib.sha256(rom).hexdigest()==m['sha256']
source=fetch('/try/'+m['source_file'])
assert hashlib.sha256(source).hexdigest()==m['source_sha256']
result=dict(passed=True,id=29,build=m['build'],download_url='https://uzenet.us/api/roms/29/download',
            source_url='https://uzenet.us/try/'+m['source_file'],sha256=m['sha256'],
            bytes=len(rom),catalog_visible=True,source_verified=True)
(stage/'verified-publication.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result))
