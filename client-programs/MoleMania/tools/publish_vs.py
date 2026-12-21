"""Run on the existing server: preflight by default; --publish creates build 1."""
from pathlib import Path
import hashlib,json,os,shutil,sqlite3,sys,tarfile
stage=Path('/home/ubuntu/releases/molemania-vs-build1-20261027')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
m=json.loads((stage/'official-rom.json').read_text());blob=(stage/'MOLEMANI.UZE').read_bytes()
digest=hashlib.sha256(blob).hexdigest()
assert m['room_rom_id']=='MOLENET1' and m['build']==1
assert digest=='c226430d737bb8d2c6aa6fc63d84f6117a0276f03bc89d331574f21cd1fd2374'
assert json.loads((stage/'memory.json').read_text())['sha256']==digest
q=json.loads((stage/'verification.json').read_text())
assert q['passed'] and q['rounds']==2 and q['paired_states']>=1000 and min(q['stack_gap'])>=273
assert q['uart_overruns']==q['missed_play_frames']==0 and q['cancel_rejoin'] and len(q['vs_audio_peaks'])==2
v=json.loads((stage/'graphics-verification.json').read_text());assert v['mismatches']==0 and v['pixels']==19445760
UzeNetApplication._validate_uze_blob(blob)
assert UzeNetApplication._validate_uzenet_release_identity(blob,'MOLENET1',1)
with tarfile.open(stage/'source.tar.gz') as tar:
 names=tar.getnames();assert len(names)>400
 assert all(not n.lower().endswith(('.gb','.gbc','.pem','.db')) and not n.startswith('/') and '..' not in Path(n).parts for n in names)
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('MOLENET1',include_unpublished=True)
if old:
 assert old['sha256']==digest and old['build']==1 and old['published'], 'Catalog changed; inspect before publishing'
 print(json.dumps({'id':old['id'],'unchanged':True,'sha256':digest}));raise SystemExit(0)
assert not store.find_official_rom_release_by_sha256(digest)
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
if '--publish' not in sys.argv:
 print(json.dumps({'ready':True,'sha256':digest,'bytes':len(blob),'identity':'MOLENET1','build':1}));raise SystemExit(0)
backup=stage/'accounts-before.db';assert not backup.exists()
with sqlite3.connect(store.database_path) as src, sqlite3.connect(backup) as dst:src.backup(dst)
backup.chmod(0o600)
roms=Path('/var/lib/uzenet/roms');target=roms/('molemania-'+digest+'.uze');assert not target.exists()
downloads=Path('/opt/uzenet/uzenet-site/downloads/molemania-vs-build1');assert not downloads.exists()
notes=('All 16 original VS arenas; Muddy/Jinbe role swap, skill settings, cabbage scoring and regrowth, dropped-hoe retrieval, boots, Maggie, match wins, original-derived gameplay music and hoe effects. Requires 128 KiB SPI RAM and provisioned UzeNet v4 controlled-client firmware. Both consoles need this build. Paired actual-AVR tests passed both rounds, sound, lost-reply recovery, checksum checks and cancel/rejoin with no UART overruns or missed play frames; minimum measured stack headroom 273 bytes. Physical consoles, Wi-Fi and Internet-latency gameplay remain untested. Public browser loads and renders the menu, but the automated gameplay test could not advance it; browser VS play is not verified. Original transition cues, fine boot/Maggie timing and Quest Level 1 completion remain outstanding. Source: /downloads/molemania-vs-build1/source.tar.gz. Controls and details: /downloads/molemania-vs-build1/UZENET.md.')
downloads.mkdir();downloads.chmod(0o755)
for name in ['source.tar.gz','UZENET.md','README.md','official-rom.json','memory.json']:
 shutil.copyfile(stage/name,downloads/name);(downloads/name).chmod(0o644)
with target.open('xb') as f:f.write(blob)
owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid);target.chmod(0o640)
try:
 result=store.create_official_rom(actor[0],'MOLENET1',1,'Mole Mania','VS development build 1','Native Mole Mania port with two-console UzeNet VS across all 16 original arenas. Quest Mode is unfinished. Requires 128 KiB SPI RAM.',notes,'MOLEMANI.UZE',target.name,len(blob),digest,'codex-release')
except BaseException:
 target.unlink();raise
receipt={k:result[k] for k in ['id','room_rom_id','build','version','sha256','published']}
receipt.update(download_url='https://uzenet.us/api/roms/'+str(result['id'])+'/download',source_url='https://uzenet.us/downloads/molemania-vs-build1/source.tar.gz',hardware_tested=False,browser_gameplay_verified=False)
(stage/'published.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(receipt))
