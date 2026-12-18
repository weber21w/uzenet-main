#!/usr/bin/env python3
"""Read-only public downloads/manifest, plus a rejected stale dummy request."""
from pathlib import Path
import hashlib,json,re,socket,ssl,struct,urllib.request,zlib
ROOT=Path(__file__).resolve().parent
m=json.loads((ROOT/'release/release.json').read_text())
def get(path):
    req=urllib.request.Request('https://uzenet.us'+path,headers={'Cache-Control':'no-cache'})
    with urllib.request.urlopen(req,timeout=30) as response:return response.read()
blob=get('/api/roms/37/download');assert len(blob)==m['file_size'] and hashlib.sha256(blob).hexdigest()==m['sha256']
card=get('/roms.html').decode();assert m['sha256'] in card and 'untool-2026121501' in card and 'Shows the service agreement' in card
for line in (ROOT/'release/SHA256SUMS.txt').read_text().splitlines():
    digest,name=line.split('  ');assert Path(name).name==name
    data=get('/downloads/untool-2026121501/'+name);assert hashlib.sha256(data).hexdigest()==digest,name
policy=json.loads(get('/api/service-agreement'))
assert policy['version']=='2026-12-14-v1' and policy['sha256']=='1eea48156e59cd9edb682058c31e2ff3f2d7bc45ccc686e434160d30278ea3c4'
ca=(ROOT/'checkout/client-programs/UNTool/build/firmware/UZCA.BIN').read_bytes()
roots=re.findall(b'-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----',ca,re.S);assert len(roots)==2
context=ssl.create_default_context(cadata=b'\n'.join(roots).decode())
def exchange(line):
    with socket.create_connection(('uzenet.us',34568),timeout=15) as raw:
        with context.wrap_socket(raw,server_hostname='uzenet.us') as wire:
            wire.sendall(line.encode()+b'\n');data=b''
            while part:=wire.recv(4096):data+=part
            return data
assert exchange('UZHEALTH1')==b'UZHEALTH1 OK\n'
manifest=exchange('UZTOOLVER1 UNTOOL00');assert manifest[:16]==b'UZVER001UNTOOL00'
build,size,crc=struct.unpack('<III',manifest[16:]);assert (build,size,crc)==(m['build'],len(blob),zlib.crc32(blob))
denied=exchange('UZENROLL2 INVALID AGREE:old');assert denied[:6]==b'UZE2\x02\x01' and b'AGREEMENT HAS CHANGED' in denied
result=dict(passed=True,build=build,bytes=size,sha256=m['sha256'],crc32=crc,tls_verified=True,health_ok=True,stale_acceptance_rejected=True,public_artifacts_verified=7,policy_digest_unchanged=True,real_accounts_created=0,hardware_tested=False)
(ROOT/'public-verification.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result))
