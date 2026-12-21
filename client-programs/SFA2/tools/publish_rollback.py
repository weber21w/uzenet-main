"""Run on uzenet.us from the reviewed private release directory."""
from pathlib import Path
import hashlib, json, os, shutil, subprocess, sys, tarfile

r = Path('/home/ubuntu/releases/sfa2-rollback-20261024')
site = Path('/opt/uzenet/uzenet-site/try')
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
checks = json.loads((r/'verification.json').read_text())
backend = json.loads((r/'backend-checks.json').read_text())
assert checks['passed'] and backend['passed'] and checks['build'] == 4
assert sha(r/'SFA2.uze') == checks['sha256']
assert 'PASS: browser boots' in (r/'browser-smoke.log').read_text()
assert json.loads((r/'network-session-checks.json').read_text())['passed']
assert 'all 160 pixels match' in (r/'pixel-test.log').read_text()
assert "'menu_during_call': True" in (r/'title-test.log').read_text()
live = Path('/opt/uzenet/uzenet-browser/endpoint.so')
assert sha(live) == backend['old_sha256'], 'Live backend changed; re-review required'
assert sha(site/'cuzebox.wasm') == '55a78fa2af1601d67c90ff49c349e099c408ecb92a10939643559393ce169fba', 'Browser changed; re-review required'
sys.path.insert(0, '/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
store = AccountStore.__new__(AccountStore)
store.database_path = '/var/lib/uzenet/accounts.db'
old = store.get_official_rom_by_room_id('SFA2NET1', include_unpublished=True)
assert old['build'] == 3 and old['sha256'] == 'b63a714c3a306da6850286688d0bebfbe6acc6f0322ae06b35f508e74439d715'
blob = (r/'SFA2.uze').read_bytes()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob, 'SFA2NET1', 4)
(r/'previous-rom.json').write_text(json.dumps(old, indent=2)+'\n')
with store.connect() as db:
    actor = db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor

# Versioned assets leave the JS/WASM pair used by existing sessions intact.
out = r/'web-source/cuzebox-ex/_obj_/emscripten'
js = (out/'cuzebox.js').read_text()
assert 'cuzebox.wasm' in js
(site/'cuzebox-rollback4.js').write_text(js.replace('cuzebox.wasm', 'cuzebox-rollback4.wasm'))
shutil.copyfile(out/'cuzebox.wasm', site/'cuzebox-rollback4.wasm')
for name in ['index.html', 'build.json', 'source.tar.gz']:
    shutil.copyfile(site/name, r/('previous-'+name))
with tarfile.open(r/'source.tar.gz', 'w:gz') as archive:
    archive.add(r/'web-source/cuzebox-ex', arcname='cuzebox-ex',
                filter=lambda info: None if '/_obj_' in info.name else info)
shutil.copyfile(r/'source.tar.gz', site/'source.tar.gz')
metadata = json.loads((site/'build.json').read_text())
metadata['features'].append('rollback-settle-v1')
for name in ['cuzebox-rollback4.js', 'cuzebox-rollback4.wasm', 'source.tar.gz']:
    metadata['sha256'][name] = sha(site/name)
(site/'build.json').write_text(json.dumps(metadata, indent=2)+'\n')
index = (site/'index.html').read_text()
assert 'cuzebox.js?v=' in index
(site/'index.html.new').write_text(index.replace('cuzebox.js?v=', 'cuzebox-rollback4.js?v='))
os.replace(site/'index.html.new', site/'index.html')
download = Path('/opt/uzenet/uzenet-site/downloads/sfa2-rollback-20261024')
download.mkdir(exist_ok=True)
for name in ['esp8266-rollback.zip', 'verification.json', 'sfa2-source.zip']:
    shutil.copyfile(r/name, download/name)

shutil.copyfile(live, r/'previous-endpoint.so')
shutil.copyfile(r/'endpoint.so', live.with_suffix('.so.new'))
os.replace(live.with_suffix('.so.new'), live)
subprocess.run(['systemctl', 'restart', 'uzenet-browser'], check=True)
subprocess.run(['systemctl', 'is-active', '--quiet', 'uzenet-browser'], check=True)

roms = Path('/var/lib/uzenet/roms')
target = roms/('sfa2-'+checks['sha256']+'.uze')
with target.open('xb') as f:
    f.write(blob)
target.chmod(0o640)
os.chown(target, roms.stat().st_uid, roms.stat().st_gid)
result = store.update_official_rom(actor[0], old['id'], 'SFA2NET1', 4,
    old['title'], '2026-10-24 rollback', old['description'],
    'GGPO-style prediction and rollback: four-tick prediction window, SPI RAM snapshots, and corrected replay without rendering. Confirmed-state checksums, automatic delay, player names and lockstep barriers retained. Two-AVR delayed-input and desync tests passed, with zero measured audio underruns and at least 62 bytes stack headroom. Requires updated ESP firmware with SETTLE support, or reload the updated browser emulator. Both players must use build 4. Physical hardware and live Internet match performance remain unverified. Firmware: https://uzenet.us/downloads/sfa2-rollback-20261024/esp8266-rollback.zip Source: https://uzenet.us/downloads/sfa2-rollback-20261024/sfa2-source.zip',
    'SFA2.uze', target.name, len(blob), checks['sha256'], 'local-deploy')
(r/'published-rom.json').write_text(json.dumps(result, indent=2)+'\n')
print('Published SFA2 build 4:', checks['sha256'])
