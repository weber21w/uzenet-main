"""Prepare a build-2 release against an exact snapshot of uzenet.us."""
from pathlib import Path
import datetime,hashlib,json,re,shutil,sys,tarfile
project=Path(__file__).resolve().parents[1]
base=project/'default/deploy';live=base/'live';out=base/'release'
out.mkdir(exist_ok=True,parents=True)
sys.path.insert(0,str(project/'server'))
from install_uzenet import adapter_patch,gateway_patch,browser_patch
for name,patch in [('adapter.py',adapter_patch),('fujinet_gateway.py',gateway_patch),('uzenet.js',browser_patch)]:
    before=(live/name).read_text(encoding='utf-8');after=patch(before);assert after!=before,name+' already installed'
    (out/name).write_text(after,encoding='utf-8',newline='\n')
s,n=re.subn(r'uzenet\.js\?v=[^"\s>]+','uzenet.js?v=chinese-checkers-build2',(live/'index.html').read_text(encoding='utf-8'));assert n==1
(out/'index.html').write_text(s,encoding='utf-8',newline='\n')
s=(live/'Caddyfile').read_text();anchor='\thandle /api/* {';assert s.count(anchor)==1 and '/chinese-checkers/' not in s
s=s.replace(anchor,'\thandle /chinese-checkers {\n\t\tredir /chinese-checkers/ 308\n\t}\n\thandle_path /chinese-checkers/* {\n\t\treverse_proxy 127.0.0.1:8097\n\t}\n'+anchor)
(out/'Caddyfile').write_text(s,encoding='utf-8',newline='\n')
s=(live/'all-games.conf').read_text();anchor='ExecStart=/usr/bin/python3 /opt/uzenet/fujinet/adapter.py '
assert s.count(anchor)==1 and '--chinese-checkers' not in s
s='\n'.join(line+' --chinese-checkers --chinese-checkers-port 8097' if line.startswith(anchor) else line for line in s.splitlines())+'\n'
(out/'all-games.conf').write_text(s,encoding='utf-8',newline='\n')
for name in ('checkers_engine.py','checkers_bots.py','checkers_service.py','chinese_checkers_adapter.py','geometry.json','PROTOCOL.md','ATARI_CLIENT.md'):
    shutil.copyfile(project/'server'/name,out/name)
for name in ('FN_CHNCK.UZE','validation.json'):shutil.copyfile(project/'default'/name,out/name)
shutil.copyfile(project/'official-rom.json',out/'official-rom.json')
shutil.copyfile(project/'server/deploy_remote.py',out/'deploy_remote.py')
shutil.copyfile(project/'tools/public_smoke.py',out/'test_public.py')
with tarfile.open(out/'chinese-checkers-source-build2.tar.gz','w:gz') as archive:
    for p in project.rglob('*'):
        rel=p.relative_to(project)
        if not p.is_file() or '__pycache__' in rel.parts:continue
        if rel.parts[0]=='default' and rel.as_posix() not in ('default/Makefile','default/validation.json'):continue
        if p.suffix in ('.pyc','.exe','.o','.zip'):continue
        archive.add(p,arcname='fujinet-chinese-checkers/'+rel.as_posix())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
manifest={'release_name':'chinese-checkers-build2-'+datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%d-%H%M%S'),
          'old':{p.name:sha(p) for p in live.iterdir() if p.is_file()},
          'new':{p.name:sha(p) for p in out.iterdir() if p.is_file() and p.name!='manifest.json'}}
(out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
# Exercise the deployed allowlist against split frames and forbidden lengths.
sys.path.insert(0,str(out));from fujinet_gateway import FujinetCommands
identity=b'\x20FNCHNCK1\x26\x00\x00\x35\x00';request=b'\xf8\x82'+bytes([13,1,0,1])+bytes(126)
g=FujinetCommands();assert g.feed(identity[:5])==b'';assert g.feed(identity[5:]+request)==identity+request
for bad in (b'\xf8\x82'+bytes([12])+bytes(129),b'\xf8\x0c'+bytes(12),b'\x10'):
    g=FujinetCommands();g.feed(identity)
    try:g.feed(bad)
    except ValueError:pass
    else:raise AssertionError('Forbidden gateway input accepted')
print(manifest['release_name']);print('Source archive, ROM, service, routing and bounded browser gateway prepared.')
