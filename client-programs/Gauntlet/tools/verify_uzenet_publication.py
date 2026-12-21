"""Verify both public downloads, metadata, and retention of the previous build."""
from pathlib import Path
import hashlib,json,sys,urllib.request
release=Path(sys.argv[1]).resolve();m=json.loads((release/'manifest.json').read_text())
base='https://uzenet.us';static=base+'/downloads/gauntlet-development-build'+str(m['build'])
def request(url,method='GET'):
    return urllib.request.urlopen(urllib.request.Request(url,method=method,headers={'User-Agent':'Gauntlet-release-verification/2','Cache-Control':'no-cache'}),timeout=30)
with request(base+'/api/roms?verify='+m['sha256'][:16]) as response:catalog=json.load(response)
entry=next(r for r in catalog['roms'] if r['room_rom_id']==m['room_rom_id'])
assert entry['id']==m['previous']['id'] and entry['build']==m['build'] and entry['published']
for key in ('title','version','sha256','file_size','file_name','description','release_notes'):assert entry[key]==m[key],key
downloads=[]
for url in (base+entry['download_url'],static+'/'+m['file_name']):
    h=hashlib.sha256();size=0
    with request(url) as response:
        assert response.status==200
        disposition=response.headers.get('Content-Disposition','')
        while data:=response.read(1048576):h.update(data);size+=len(data)
    assert size==m['file_size'] and h.hexdigest()==m['sha256'],url
    downloads.append(dict(url=url,file_size=size,sha256=h.hexdigest(),content_disposition=disposition))
with request(static+'/manifest.json') as response:assert json.load(response)==m
previous=base+'/downloads/gauntlet-development-build'+str(m['previous']['build'])
with request(previous+'/manifest.json') as response:old=json.load(response)
assert old['build']==m['previous']['build'] and old['sha256']==m['previous']['sha256']
with request(previous+'/'+old['file_name'],'HEAD') as response:
    assert response.status==200 and int(response.headers['Content-Length'])==old['file_size']
report=dict(passed=True,id=entry['id'],build=entry['build'],version=entry['version'],file_size=m['file_size'],sha256=m['sha256'],
    downloads=downloads,download_url=downloads[0]['url'],static_url=downloads[1]['url'],catalog_visible=True,
    public_manifest_verified=True,previous_build_retained=True,browser_gameplay_tested=False)
(release/'publication.json').write_text(json.dumps(report,indent=2)+'\n')
(release/'catalog-after.json').write_text(json.dumps(catalog,indent=2)+'\n');print(json.dumps(report,indent=2))
