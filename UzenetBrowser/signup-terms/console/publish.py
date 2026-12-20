from pathlib import Path
import hashlib,json,os,shutil,sys

R=Path(__file__).resolve().parent
release=R/'release';site=Path('/opt/uzenet/uzenet-site');roms=Path('/var/lib/uzenet/roms')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
import public_tool_update

m=json.loads((release/'release.json').read_text());blob=(release/'UN_TOOL.UZE').read_bytes()
assert (m['version'],m['build'],m['room_rom_id'],m['file_name'])==('1.2',2026121501,'UNTOOL00','UN_TOOL.UZE')
assert len(blob)==m['file_size']==8514048
assert hashlib.sha256(blob).hexdigest()==m['sha256']=='edd410d33fb60ede2c46af64595ead30e203b77815574b30bb46c258bbbda535'
required={'UN_TOOL.UZE','README.txt','BUILD_SOURCE.txt','release.json','verification.json','source.tar.gz','download-card.html'}
checked=set()
for line in (release/'SHA256SUMS.txt').read_text().splitlines():
    digest,name=line.split('  ')
    assert name in required and Path(name).name==name and not (release/name).is_symlink()
    assert hashlib.sha256((release/name).read_bytes()).hexdigest()==digest
    checked.add(name)
assert checked==required
verification=json.loads((release/'verification.json').read_text())
assert verification['rom_validated'] and not verification['hardware_tested']
assert verification['source_baseline_archive_sha256']=='f91f8bc468e2541e59ef2d9937a2fe3820e86f5b75b36114a0aaeb5d7822e0a5'
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
store=object.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom(37);previous=store.list_official_rom_releases(37)
assert old['room_rom_id']=='UNTOOL00' and old['published']
assert old['build']==2026121405 and old['sha256']=='0143baae1d1534e42f7f9eac8b1a740e4c355ba9688452046d3f5c986e935906'
backup=R/'backup';backup.mkdir(mode=0o700,exist_ok=False)
(backup/'catalog.json').write_text(json.dumps({'current':old,'releases':previous},indent=2)+'\n')
os.chmod(backup/'catalog.json',0o600)
page=site/'roms.html';original=page.read_bytes();text=original.decode()
(backup/'roms.html').write_bytes(original);os.chmod(backup/'roms.html',0o600)
start=text.index('  <section class="card pageCard" id="uzenet-tool">')
end=text.index('  </section>',start)+len('  </section>')
assert 'untool-2026121405' in text[start:end] and old['sha256'] in text[start:end]
newpage=text[:start]+(release/'download-card.html').read_text().rstrip()+text[end:]
assert m['sha256'] in newpage and '2026121501' in newpage and 'Shows the service agreement' in newpage and 'class="btn primary"' in newpage
name=f"tool-UNTOOL00-{m['build']}-{m['sha256'][:16]}.uze";target=roms/name
oldstat=(roms/old['stored_name']).stat()
with target.open('xb') as output:
    output.write(blob);output.flush();os.fsync(output.fileno())
os.chown(target,oldstat.st_uid,oldstat.st_gid);os.chmod(target,0o644)
image,crc=public_tool_update.open_release(roms,(m['build'],m['file_name'],name,len(blob),m['sha256']));image.close()
web=site/'downloads'/('untool-'+str(m['build']));assert not web.exists()
shutil.copytree(release,web);os.chmod(web,0o755)
for path in web.iterdir():os.chmod(path,0o644)
pending=page.with_name('.roms.html.untool-2026121501.tmp');stat=page.stat()
with pending.open('x') as output:output.write(newpage);output.flush();os.fsync(output.fileno())
os.chown(pending,stat.st_uid,stat.st_gid);os.chmod(pending,stat.st_mode&0o777)
assert page.read_bytes()==original,'Downloads page changed during publication'
current=store.get_official_rom(37);assert (current['build'],current['sha256'])==(old['build'],old['sha256'])
description='Offline setup for 1, 2 or 4 MiB ESP8266 UzeNet modules: install bundled firmware, configure WiFi and enroll the device. Includes terminal and diagnostics.'
updated=store.update_official_rom(None,37,m['room_rom_id'],m['build'],m['title'],m['version'],description,m['release_notes'],m['file_name'],name,len(blob),m['sha256'],None)
try:
    os.replace(pending,page)
except BaseException:
    prior=next(x for x in previous if x['stored_name']==old['stored_name'])
    store.select_official_rom_release(None,37,prior['id'],None)
    raise
assert public_tool_update.current(store.database_path,'UNTOOL00')[0]==m['build']
assert hashlib.sha256(target.read_bytes()).hexdigest()==m['sha256']
result=dict(published=True,version=m['version'],build=m['build'],sha256=m['sha256'],crc32=crc,
    stored_name=name,public_directory=str(web),page_sha256=hashlib.sha256(page.read_bytes()).hexdigest(),
    hardware_tested=False,previous_release_preserved=True)
(R/'result.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result))
