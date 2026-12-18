"""Publish verified build 20 without changing shared services or firmware."""
from pathlib import Path
import hashlib,json,os,sys,urllib.request

p=Path('/home/ubuntu/releases/rcf1-opacity-20261027')
r=p/'source/uzenet-master/client-programs/RCF1'
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication

checks=json.loads((p/'publication-verification.json').read_text())
browser=json.loads((p/'publish-browser.json').read_text())
assert checks['passed'] and checks['build']==20 and checks['release_validators']==43
assert browser['passed'] and browser['build']==20 and browser['state']['late']==0
blob=(r/'default/RcProAm.uze').read_bytes();digest=hashlib.sha256(blob).hexdigest()
assert digest==checks['rom_sha256']=='38a5869924225873be4165fcad52191b129b394fe07a2d9763f15ce63da664ad'
assert checks['application_bytes']==61428
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'RCF1SNP2',20)
source=p/checks['source_archive'];assert hashlib.sha256(source.read_bytes()).hexdigest()==checks['source_sha256']
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('RCF1SNP2',include_unpublished=True)
assert old['build']==12 and old['sha256']=='dca72b1248b4efb452f2602f7fb71b391961654bda8a14607f9015d6e919c6c4','Live release changed; inspect before publishing'
(p/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor

def install(data,target,mode,owner=None):
 if target.exists():assert target.read_bytes()==data,target
 else:
  with target.open('xb') as f:f.write(data)
 target.chmod(mode)
 if owner:os.chown(target,*owner)

downloads=Path('/opt/uzenet/uzenet-site/downloads/rcf1-lobby-1')
install(source.read_bytes(),downloads/source.name,0o644)
install((p/'publication-verification.json').read_bytes(),downloads/'rcf1-build20-validation.json',0o644)
sums=f"{digest}  RCPROAM.UZE\n{checks['source_sha256']}  {source.name}\n"
install(sums.encode(),downloads/'rcf1-build20-SHA256SUMS.txt',0o644)
roms=Path('/var/lib/uzenet/roms');target=roms/('rcf1-'+digest+'.uze')
install(blob,target,0o640,(roms.stat().st_uid,roms.stat().st_gid))
notes=('Opacity-aware sprite compositing allocates RAM tiles only for cells containing visible pixels and shares them across overlapping sprites. Average car footprint falls 27.4%; a controlled 512-car presentation test reduced omitted cars from 98 to zero. Assembly physics and rendering helpers preserve behavior without extra static SRAM. ROM uses 61,428 bytes. Stress testing measured 59.83 host / 60.00 guest updates/sec; occasional long host updates remain. All 43 release checks, AVR pixel/physics tests, two-client GP continuation and live-browser racing passed. Hardware remains untested. Keep RCPROAM.UZE in the SD root and update every player. Source: https://uzenet.us/downloads/rcf1-lobby-1/rcf1-build20-source.tar.gz')
assert len(notes)<=1000
result=store.update_official_rom(actor[0],old['id'],'RCF1SNP2',20,'RCF1','2026-10-27 sprite optimization',old['description'],notes,'RCPROAM.UZE',target.name,len(blob),digest,'local-deploy')
assert result['published'] and result['build']==20 and result['sha256']==digest
(p/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
print('PUBLISHED build 20',digest,flush=True)

public={}
def get(url):
 data=urllib.request.urlopen(url,timeout=60).read();public[url]={'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest()};return data
base='https://uzenet.us'
catalog=json.loads(get(base+'/api/roms/by-id/52434631534e5032?verify=rcf1-build20'))['rom']
assert catalog['build']==20 and catalog['sha256']==digest
assert hashlib.sha256(get(base+catalog['download_url']+'?verify=rcf1-build20')).hexdigest()==digest
assert hashlib.sha256(get(base+'/downloads/rcf1-lobby-1/'+source.name)).hexdigest()==checks['source_sha256']
assert json.loads(get(base+'/downloads/rcf1-lobby-1/rcf1-build20-validation.json'))==checks
assert get(base+'/downloads/rcf1-lobby-1/rcf1-build20-SHA256SUMS.txt')==sums.encode()
catalog_list=json.loads(get(base+'/api/roms?verify=rcf1-build20'))['roms']
assert next(rom for rom in catalog_list if rom['room_rom_id']=='RCF1SNP2')['sha256']==digest
(p/'public-verification.json').write_text(json.dumps({'passed':True,'build':20,'checks':public},indent=2)+'\n')
print('PASS public catalog, ROM download, source archive, validation and checksums',flush=True)
