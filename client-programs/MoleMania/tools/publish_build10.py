"""Server-side build 10 preflight; --publish updates catalog 34, retaining build 1."""
from pathlib import Path
import hashlib,json,os,shutil,sqlite3,sys,tarfile

stage=Path('/home/ubuntu/releases/molemania-build10-20261028')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
for name,digest in json.loads((stage/'manifest.json').read_text()).items():
    assert sha(stage/name)==digest,name
m=json.loads((stage/'official-rom.json').read_text())
blob=(stage/'MOLEMANI.UZE').read_bytes();digest=hashlib.sha256(blob).hexdigest()
assert m['room_rom_id']=='MOLENET1' and m['build']==10
assert digest=='853aa54528e9e7719c6ee9579359c363d6235bbb3b87496f927744f1f461beff'
r=json.loads((stage/'release-build10.json').read_text())
assert r['sha256']==r['memory']['sha256']==digest and r['memory']['flash']==60522
v=r['validation'];n=v['network_avr'];q=v['room15_avr']
assert n['passed'] and n['rounds']==2 and n['paired_states']==995
assert n['uart_overruns']==n['missed_play_frames']==0 and n['cancel_rejoin'] and n['lost_reply_recovered']
assert min(n['stack_gap'])>=204 and len(n['vs_audio_peaks'])==2
assert q['passed'] and q['pixels_verified']==230400 and q['final']['live_missed']==0
assert v['host_pixels']['mismatches']==0 and v['host_pixels']['pixels']==26265600
assert v['transitions']['passed'] and v['transitions']['total']==34560
assert v['instructions']['pixels_exact']
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'MOLENET1',10)
with tarfile.open(stage/'source.tar.gz') as tar:
    members=tar.getmembers();assert len(members)>400
    assert all(x.isfile() and not x.name.startswith('/') and '..' not in Path(x.name).parts
               and not x.name.lower().endswith(('.gb','.gbc','.pem','.db')) for x in members)
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('MOLENET1',include_unpublished=True)
assert old and old['id']==34 and old['published']
if old['build']==10:
    assert old['sha256']==digest
    print(json.dumps({'id':34,'build':10,'unchanged':True,'sha256':digest}));raise SystemExit(0)
assert old['build']==1 and old['sha256']=='c226430d737bb8d2c6aa6fc63d84f6117a0276f03bc89d331574f21cd1fd2374'
assert max(x['build'] for x in store.list_official_rom_releases(34))<10
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
if '--publish' not in sys.argv:
    print(json.dumps({'ready':True,'id':34,'previous_build':1,'build':10,'sha256':digest,'bytes':len(blob)}));raise SystemExit(0)
backup=stage/'accounts-before.db';assert not backup.exists()
fd=os.open(backup,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600);os.close(fd)
with sqlite3.connect(store.database_path) as src,sqlite3.connect(backup) as dst:src.backup(dst)
(stage/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
roms=Path('/var/lib/uzenet/roms');target=roms/('molemania-'+digest+'.uze')
downloads=Path('/opt/uzenet/uzenet-site/downloads/molemania-build10')
assert not target.exists() and not downloads.exists()
downloads.mkdir(mode=0o755)
for name in ['source.tar.gz','UZENET.md','README.md','GAMEPLAY_CHECKLIST.md','official-rom.json','memory.json','release-build10.json']:
    shutil.copyfile(stage/name,downloads/name);(downloads/name).chmod(0o644)
with target.open('xb') as f:f.write(blob)
owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid);target.chmod(0o640)
fresh=store.get_official_rom(34)
assert fresh['build']==old['build'] and fresh['sha256']==old['sha256'],'Concurrent catalog change'
notes=('Quest main route through room 1-15, optional room 1-14 and bonus round; directional movement animation, readable signs, Recovery/Surrender, two-stone puzzle and five patrols. '
       'Build 10 compacts room routing, freeing 512 flash bytes. Kangaroon, level completion and saving remain unfinished. '
       'Includes all 16 VS arenas over UzeNet; both consoles need build 10, 128 KiB SPI RAM and provisioned v4 controlled-client firmware. '
       'Validated: 34,560 routing comparisons, 26,265,600 host pixel comparisons, 230,400 AVR scanout pixels, and 995 paired AVR states with audio, lost-reply recovery and cancel/rejoin; no missed play frames or UART overruns. '
       'Physical hardware, Wi-Fi/Internet latency and browser gameplay remain unverified. Bonus AI and VS animation/boot/Maggie fidelity remain provisional. '
       'Source: /downloads/molemania-build10/source.tar.gz. Controls: /downloads/molemania-build10/UZENET.md. Remaining work: /downloads/molemania-build10/GAMEPLAY_CHECKLIST.md.')
result=store.update_official_rom(actor[0],34,'MOLENET1',10,'Mole Mania',m['version'],
    'Native Mole Mania development port: Quest through room 1-15 and two-console UzeNet VS. Boss, completion and saving unfinished. Requires 128 KiB SPI RAM.',
    notes,'MOLEMANI.UZE',target.name,len(blob),digest,'codex-release')
assert result['build']==10 and result['sha256']==digest and result['published']
receipt={k:result[k] for k in ['id','room_rom_id','build','version','sha256','published']}
receipt.update(download_url='https://uzenet.us/api/roms/34/download',source_url='https://uzenet.us/downloads/molemania-build10/source.tar.gz',previous_build_retained=True,hardware_tested=False,browser_gameplay_verified=False)
(stage/'published.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(receipt))
