"""Verify anonymous catalog selection and every published build-62 download."""
from pathlib import Path
import hashlib,json,urllib.request
root=Path(__file__).resolve().parents[1];release=root/'tests/build/release62'
expected='a2cbeec1558e242365d871e0d00b1dae1543d5b06e2d430c28d7d735cfa2ad74'
base='https://uzenet.us'
with urllib.request.urlopen(base+'/api/roms',timeout=40) as response:
    data=json.load(response)
entries=data.get('roms',[]) if isinstance(data,dict) else data
catalog=next(v for v in entries if v['room_rom_id']=='JNBBOT01')
assert catalog['id']==25 and catalog['build']==62 and catalog['sha256']==expected
assert catalog['published'] and catalog['file_size']==1127424
manifest=json.loads((release/'manifest.json').read_text())
files={'JUMPNBMP.UZE':'/api/roms/25/download',
       **{'downloads/'+name:'/downloads/jumpnbump-62/'+name for name in ['README.txt','source.tar.gz','browser-source.tar.gz','SHA256SUMS.txt']}}
downloads={}
for name,url in files.items():
    digest=hashlib.sha256();size=0;blob=bytearray()
    with urllib.request.urlopen(base+url,timeout=40) as response:
        assert response.status==200
        while chunk:=response.read(65536):
            digest.update(chunk);size+=len(chunk)
            if name=='JUMPNBMP.UZE':blob.extend(chunk)
    assert digest.hexdigest()==manifest[name] and size==(release/name).stat().st_size,name
    if blob:
        at=blob.find(b'UZROMID1JNBBOT01');assert at>=512 and int.from_bytes(blob[at+16:at+20],'little')==62
    downloads[name]={'url':base+url,'sha256':digest.hexdigest(),'bytes':size,'status':200}
report={'build':62,'passed':True,'catalog':catalog,'downloads':downloads}
(release/'public-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS public catalog selects build 62; complete ROM and all four release download hashes match staging')
