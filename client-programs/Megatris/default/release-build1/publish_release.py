from pathlib import Path
import hashlib,json,os,sqlite3,sys
stage=Path(__file__).resolve().parent
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
blob=(stage/'MEGATRIS.UZE').read_bytes()
test=json.loads((stage/'results.json').read_text())
digest=hashlib.sha256(blob).hexdigest()
assert digest==test['rom_sha256']=='b914fa55a503772cdc5247290bb568fe6913be42118f6b2b4d53810120e12768'
assert test['passed'] and test['final_result_verified'] and test['menu_return'] and test['server_verification']
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'MEGATR01',1)
store=AccountStore.__new__(AccountStore)
store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('MEGATR01',include_unpublished=True)
if old:
    assert old['sha256']==digest and old['build']==1 and old['published'], 'Existing entry differs'
    print(json.dumps({'id':old['id'],'unchanged':True,'sha256':digest}))
    sys.exit(0)
assert not store.find_official_rom_release_by_sha256(digest)
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor
if '--publish' not in sys.argv:
    print(json.dumps({'ready':True,'sha256':digest,'bytes':len(blob)}))
    sys.exit(0)
backup=stage/'accounts-before.db'
assert not backup.exists()
os.umask(0o077)
with sqlite3.connect(store.database_path) as source, sqlite3.connect(backup) as dest:
    source.backup(dest)
backup.chmod(0o600)
roms=Path('/var/lib/uzenet/roms')
target=roms/('megatris-'+digest+'.uze')
with target.open('xb') as output: output.write(blob)
target.chmod(0o640)
owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
try:
    result=store.create_official_rom(actor[0],'MEGATR01',1,'Megatris','2026-10-24 build 1',
        'Falling-block puzzle game with solo, local two-player, UzeNet versus and full-strength CPU skills 1-9. Includes graphics, music and sound effects. No SPI RAM required.',
        'Initial UzeNet release. Preserves full eight-wide two-ply CPU search and evaluation through shared CPU/network memory and lossless used-graphics packing. Requires provisioned UART-v4 firmware saved at 115200 baud. Live uzenet.us test passed 475 synchronized simulation ticks, natural game-over, matching final results and menu return with TLS verification enabled. Debugger-stepped emulator correctness test; physical hardware and real-time latency remain untested. Use this build on both consoles.',
        'MEGATRIS.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
    target.unlink()
    raise
(stage/'published.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({'id':result['id'],'published':result['published'],'sha256':digest}))
