"""Publish a reviewed, tested release from its private server staging directory.

Run as administrator on uzenet.us after uploading WOLFEX.UZE, manifest.json and
the build 7 validation reports into this script's directory. Uses the catalog's normal
validation, release history and audit methods. Does not change server services.
"""
from pathlib import Path
import hashlib, json, os, sqlite3, sys

release=Path(__file__).resolve().parent
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication

manifest=json.loads((release/'manifest.json').read_text())
test=json.loads((release/'uzenet-emulator-checks.json').read_text())
game=json.loads((release/'link-emulator-checks.json').read_text())
live=json.loads((release/'uzenet-live-checks.json').read_text())
validation=json.loads((release/'network-respawn-validation.json').read_text())
blob=(release/'WOLFEX.UZE').read_bytes()
digest=hashlib.sha256(blob).hexdigest()
assert digest==manifest['sha256'] and len(blob)==manifest['file_size']
assert test['passed'] and test['server']=='localhost'
assert test['rom_sha256']==hashlib.sha256(blob[512:512+int.from_bytes(blob[8:12],'little')]).hexdigest()
assert game['passed'] and game['rom_sha256']==test['rom_sha256']
assert manifest['build']==7 and validation['build']==7
assert live['passed'] and live['server']=='uzenet.us' and live['rom_sha256']==test['rom_sha256']
assert validation['bundle_sha256']==digest
assert validation['application_sha256']==test['rom_sha256']
for name in ('game-emulator-checks.json','three-mixer-checks.json','scanout-checks.json'):
    checked=json.loads((release/name).read_text())
    assert checked['passed'] and checked['rom_sha256']==test['rom_sha256'],name
menu=json.loads((release/'menu-checks.json').read_text())
assert menu['passed'] and menu['rom_sha256']==test['rom_sha256']
assert menu['main_and_submenus'] and menu['pause_confirm_and_back'] and menu['results_back']
assert menu['marker_pixels_equal'] and menu['steady_arrow_phases']==[0,8,16,24]
assert menu['music_underruns']==menu['sfx_underruns']==0
queue=json.loads((release/'sprite-priority-checks.json').read_text())
assert queue['passed'] and len(queue['configurations'])==3
assert all(c['passed'] and c['queue_checks']==640000 and c['actor_states']==56 for c in queue['configurations'])
scanout=json.loads((release/'scanout-checks.json').read_text())
assert scanout['alternating_frames']==4 and scanout['alternating_first_pixels']==[2151,3971,2151,3971]
renderer=json.loads((release/'renderer.json').read_text())
assert renderer['passed'] and renderer['pixel_comparison'] and renderer['rom_sha256']==test['rom_sha256']
assert len(renderer['views'])==32 and validation['renderer_views']==32
assert renderer['verified_unchanged_views']==32 and renderer['identical_repeat_pairs']==16
for report in (test,game,live):
    assert len(report['state_checks'])==23 and len(report['respawns'])==3
    assert all(len(set(check['hashes']))==1 for check in report['state_checks'])
    assert all(peer['error']==0 and peer['net']==2 for peer in report['next_floor'])
assert hashlib.sha256(blob[65536:]).hexdigest()==manifest['assets_sha256']
UzeNetApplication._validate_uze_blob(blob)
assert UzeNetApplication._validate_uzenet_release_identity(blob,'WOLF3DFX',7)
store=AccountStore.__new__(AccountStore)
store.database_path='/var/lib/uzenet/accounts.db'
previous=store.get_official_rom_by_room_id('WOLF3DFX',include_unpublished=True)
assert previous and previous['id']==10 and previous['published']
if previous['sha256']==digest:
    print(json.dumps({'id':previous['id'],'unchanged':True}))
    raise SystemExit(0)
assert previous['build']==6 and previous['sha256']=='48311d59c7b1704ff46f8f42cce4ba0f01155f2097eb0ce2158556068a5f35fa', 'Catalog changed since the reviewed build 6'
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor
if '--check' in sys.argv:
    print(json.dumps({'validated':True,'previous_build':previous['build'],'build':7,'sha256':digest}))
    raise SystemExit(0)
backup=release/'accounts-before.db'
assert not backup.exists()
os.umask(0o077)
with sqlite3.connect(store.database_path) as source, sqlite3.connect(backup) as dest:
    source.backup(dest)
backup.chmod(0o600)
directory=Path('/var/lib/uzenet/roms')
target=directory/('wolf-'+digest+'.uze')
with target.open('xb') as output: output.write(blob)
target.chmod(0o640)
owner=directory.stat();os.chown(target,owner.st_uid,owner.st_gid)
try:
    result=store.update_official_rom(actor[0],previous['id'],'WOLF3DFX',7,'Wolfenduino EX',
        '2026-10-28 build 7',
        'Full 60-level game with music, digitized ADPCM sound effects, single-player and two-player co-op. Requires 4 MiB SPI RAM. Keep WOLFEX.UZE in the SD-card root; all assets are bundled.',
        'Living enemies and the co-op partner take sprite slots ahead of scenery, pickups, treasure and corpses. If living actors exceed the eight-slot limit, the nearest are retained; depth sorting still controls overlap. Disables the frame counter. Adds balanced menu spacing, a steady selection arrow, START confirmation and B BACK on every menu, plus pause-button debounce and audio refill points during menu drawing. Preserves all 60 levels, music, digitized ADPCM SFX, alternating scanlines and existing rendering optimizations without streaming audio. Two native emulators passed local UzeNet, live uzenet.us and Link Cable regressions, including matching state checkpoints, respawns and staggered level transitions. The live test exercised UDP relay fallback; public direct-peer routing and physical hardware remain unverified. Requires provisioned UART-v4 firmware, 4 MiB SPI RAM and build 7 on both consoles.',
        'WOLFEX.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
    target.unlink()
    raise
(release/'result.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({'id':result['id'],'sha256':digest,'published':result['published']}))
