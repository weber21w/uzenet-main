"""Verify anonymous public downloads against the immutable build 20 stage."""
from pathlib import Path
import hashlib,json,urllib.request,zipfile
R=Path(__file__).resolve().parents[1]
stage=R/'build/publication-20261029-build20'
m=json.loads((stage/'manifest.json').read_text())
def download(url,path,expected):
 request=urllib.request.Request(url,headers={'Cache-Control':'no-cache'})
 h=hashlib.sha256();count=0
 with urllib.request.urlopen(request,timeout=60) as response,path.open('wb') as f:
  assert response.status==200
  headers=dict(response.headers)
  while block:=response.read(65536):f.write(block);h.update(block);count+=len(block)
 assert h.hexdigest()==expected,(url,h.hexdigest(),expected)
 return dict(url=url,bytes=count,sha256=h.hexdigest(),headers=headers)
rom=download('https://uzenet.us/api/roms/29/download',stage/'downloaded-BARBARIN.UZE',m['sha256'])
assert rom['bytes']==m['bytes']
disposition=next((v for k,v in rom['headers'].items() if k.lower()=='content-disposition'),'')
assert 'BARBARIN.UZE' in disposition,disposition
source=download('https://uzenet.us/try/'+m['source_file'],stage/('downloaded-'+m['source_file']),m['source_sha256'])
with zipfile.ZipFile(stage/('downloaded-'+m['source_file'])) as z:assert z.testzip() is None
with urllib.request.urlopen('https://uzenet.us/api/roms',timeout=60) as response:
 catalog=json.load(response)
def find(value):
 if isinstance(value,dict):
  if value.get('id')==29 and value.get('room_rom_id')=='BARBNET1':return value
  for item in value.values():
   if result:=find(item):return result
 if isinstance(value,list):
  for item in value:
   if result:=find(item):return result
selected=find(catalog)
assert selected and selected['build']==20 and selected['sha256']==m['sha256'],selected
assert selected['file_name']=='BARBARIN.UZE'
report=dict(passed=True,build=20,rom=rom,source=source,catalog=selected)
(stage/'verified.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(dict(passed=True,build=20,rom_sha256=rom['sha256'],rom_bytes=rom['bytes'],source_bytes=source['bytes'])))
