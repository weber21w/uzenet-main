"""Verify public build-2 downloads against the approved local release."""
from pathlib import Path
import hashlib
import json
import urllib.request

root=Path(__file__).resolve().parents[1]
stage=root/'build/release-20261027-build2'
m=json.loads((stage/'manifest.json').read_text())
base='https://uzenet.us'
def download(path,limit):
    request=urllib.request.Request(base+path,headers={'Cache-Control':'no-cache','User-Agent':'KittyBros-release-verification'})
    with urllib.request.urlopen(request,timeout=30) as response:
        data=response.read(limit+1)
        assert response.status==200 and len(data)<=limit
        return data
lookup='/api/roms/by-id/'+m['room_rom_id'].encode().hex().upper()
metadata=json.loads(download(lookup,65536))
rom=metadata.get('rom',metadata)
assert rom['id']==31 and rom['build']==2 and rom['title']=='KittyBros'
assert rom['sha256']==m['sha256']
payload=download('/api/roms/31/download',m['file_size'])
assert len(payload)==m['file_size'] and hashlib.sha256(payload).hexdigest()==m['sha256']
(stage/'downloaded-KITTYBRS.UZE').write_bytes(payload)
source=download('/downloads/kittybros-build2/source.tar.gz',(stage/'source.tar.gz').stat().st_size)
assert hashlib.sha256(source).hexdigest()==m['source_sha256']
summary=json.loads(download('/downloads/kittybros-build2/timing-summary.json',65536))
assert summary['rom_sha256']==m['sha256']
assert summary['frames']==536 and summary['misses']==0
assert sum(case['frames'] for case in summary['scenarios'])==536
validation=json.loads(download('/downloads/kittybros-build2/validation.json',65536).decode('utf-8-sig'))
assert validation['rom_sha256']==m['sha256'] and validation['deadline_samples']==536
result=dict(published=True,id=31,build=2,url=base+'/api/roms/31/download',
    rom_sha256=m['sha256'],rom_bytes=len(payload),source_sha256=m['source_sha256'],
    public_source_verified=True,public_timing_verified=True)
(stage/'verified-publication.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result))
