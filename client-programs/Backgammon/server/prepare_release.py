"""Stage a minimal public release against downloaded live files."""
from pathlib import Path
import hashlib
import json
import re
import shutil
import sys
import tarfile
from install_handler import prepare

root=Path(__file__).resolve().parents[1]
base=root/'default/deploy'; live=base/'live'; staged=base/'release'
staged.mkdir(exist_ok=True)
original,changed=prepare(live)
(staged/'adapter.py').write_text(changed,encoding='utf-8',newline='\n')
s=(live/'fujinet_gateway.py').read_text()
anchor="b'FNCHECK1': (8, 8)"
assert s.count(anchor)==1 and 'FNBACKGM' not in s
s=s.replace(anchor,anchor+", b'FNBACKGM': (9, 20)")
(staged/'fujinet_gateway.py').write_text(s,encoding='utf-8',newline='\n')
s=(live/'uzenet.js').read_text(encoding='utf-8')
anchor="['FUJITZEE','FNBATTLE','FNCHECK1']"
assert s.count(anchor)==2
s=s.replace(anchor,"['FUJITZEE','FNBATTLE','FNCHECK1','FNBACKGM']")
(staged/'uzenet.js').write_text(s,encoding='utf-8',newline='\n')
s,n=re.subn(r'uzenet\.js\?v=[^"\s>]+','uzenet.js?v=backgammon-build1', (live/'index.html').read_text(encoding='utf-8'))
assert n==1
(staged/'index.html').write_text(s,encoding='utf-8',newline='\n')
s=(live/'Caddyfile').read_text(); anchor='\thandle /api/* {'
assert s.count(anchor)==1 and '/backgammon/' not in s
s=s.replace(anchor,'\thandle /backgammon {\n\t\tredir /backgammon/ 308\n\t}\n\thandle_path /backgammon/* {\n\t\treverse_proxy 127.0.0.1:8093\n\t}\n'+anchor)
(staged/'Caddyfile').write_text(s,encoding='utf-8',newline='\n')
for name in ('backgammon_adapter.py','backgammon_service.py','backgammon_engine.py','deploy_remote.py','PROTOCOL.md','ATARI_CLIENT.md','DEPLOYMENT.md'):
    shutil.copyfile(root/'server'/name,staged/name)
shutil.copyfile(root/'default/FNBACKGM.UZE',staged/'FNBACKGM.UZE')
shutil.copyfile(root/'official-rom.json',staged/'official-rom.json')
with tarfile.open(staged/'backgammon-source-build1.tar.gz','w:gz') as archive:
    for name in ('Backgammon.c','Backgammon.h','rules.c','build.ps1','gameinfo.properties','official-rom.json','readme.txt'):
        archive.add(root/name,arcname='Backgammon/'+name)
    archive.add(root/'default/Makefile',arcname='Backgammon/default/Makefile')
    for folder in ('data','net','server','tools','tests'):
        for p in (root/folder).rglob('*'):
            if p.is_file() and '__pycache__' not in p.parts and p.suffix not in ('.exe','.ppm','.bmp','.pyc'):
                archive.add(p,arcname='Backgammon/'+p.relative_to(root).as_posix())
manifest={'old':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in live.iterdir() if p.is_file()},
          'new':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in staged.iterdir() if p.is_file() and p.name!='manifest.json'}}
(staged/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
sys.path.insert(0,str(staged))
from fujinet_gateway import FujinetCommands
identity=b'\x20FNBACKGM\x26\x00\x00\x35\x00'
request=b'\xf8\x14'+bytes([9,1,0,1])+bytes(16)
gateway=FujinetCommands()
assert gateway.feed(identity[:6])==b''
assert gateway.feed(identity[6:]+request)==identity+request
for invalid in (b'\xf8\x14'+bytes([8])+bytes(19),b'\xf8\x08'+bytes(8),b'\x10'):
    g=FujinetCommands();g.feed(identity)
    try:g.feed(invalid)
    except ValueError:pass
    else:raise AssertionError('Gateway accepted forbidden payload')
print('Staged minimal service, bridge, public HTTP route, browser allowlist, ROM and sources; gateway checks passed.')
