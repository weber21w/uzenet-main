"""Run on the server: inspect or publish the verified build-57 release."""
from pathlib import Path
import argparse, hashlib, json, os, shutil, sqlite3, sys

parser = argparse.ArgumentParser()
parser.add_argument('--inspect', action='store_true')
args = parser.parse_args()
release = Path(__file__).resolve().parent
site = Path('/opt/uzenet/uzenet-site/try')
sys.path.insert(0, '/opt/uzenet/uzenet-api')
from account_store import AccountStore
store = AccountStore.__new__(AccountStore)
store.database_path = '/var/lib/uzenet/accounts.db'
old = store.get_official_rom_by_room_id('JNBBOT01', include_unpublished=True)
if args.inspect:
    print(json.dumps(old, indent=2))
    raise SystemExit

from app import UzeNetApplication
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
expected = '47ea47d3f862e97a5665910ba9e27f7cfa14ce3b698360c182437096719af7aa'
assert old and old['id'] == 25 and old['published']
assert old['build'] == 32 and old['sha256'] == '25d2b00bfe0da99a98f60ac0e6803c5297fbd6af40044d9fac036a68f5d87e44', 'Catalog changed; review before publishing'
for name, digest in json.loads((release / 'manifest.json').read_text()).items():
    assert sha(release / name) == digest, name
blob = (release / 'JUMPNBMP.UZE').read_bytes()
assert hashlib.sha256(blob).hexdigest() == expected and len(blob) == 1127424
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob, 'JNBBOT01', 57)
evidence = json.loads((release / 'validation.json').read_text())
assert evidence['rom_sha256'] == expected and evidence['passed']
shared_names = ('index.html', 'build.json', 'source.tar.gz', 'cuzebox-jnb10.js', 'cuzebox-jnb10.wasm')
shared = {n: sha(site / n) for n in shared_names}
assert shared['cuzebox-jnb10.js'] == 'c2365869da5a945a772a9a54e2d1bda7b022adef810a43d04392290f119c58de'
assert shared['cuzebox-jnb10.wasm'] == 'be9cc4e0a978b45f71b7dcf86249d06129948590e638656c6a7e908a3fa2210b'
with store.connect() as db:
    actor = db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor
    backup = release / 'accounts-before.db'
    fd = os.open(backup, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
    os.close(fd)
    with sqlite3.connect(backup) as target:
        db.backup(target)
(release / 'previous-rom.json').write_text(json.dumps(old, indent=2) + '\n')
(release / 'shared-before.json').write_text(json.dumps(shared, indent=2) + '\n')
downloads = site.parent / 'downloads/jumpnbump-57'
assert not downloads.exists()
shutil.copytree(release / 'downloads', downloads)
downloads.chmod(0o755)
for p in downloads.iterdir():
    p.chmod(0o644)
roms = Path('/var/lib/uzenet/roms')
target = roms / ('jumpnbump-' + expected + '.uze')
with target.open('xb') as f:
    f.write(blob)
target.chmod(0o640)
os.chown(target, roms.stat().st_uid, roms.stat().st_gid)
fresh = store.get_official_rom(25)
assert fresh['build'] == old['build'] and fresh['sha256'] == old['sha256'], 'Concurrent catalog edit'
notes = (
    'Development build 57: native AVR assembly production build with private kernel and eight-bit controller reads. '
    'Restores 17-cycle SPI writes and final CS hold; build 56 is withdrawn. '
    '29,216 SPI cases pass; fresh current-CUEX checks pass 7,304 SPI cases and 512 maximum-load host updates with zero deadline misses. '
    'Historical build-55 instruction-equivalent rendering sweep: 70,000 updates, zero misses; this is emulator evidence, not physical hardware certification or a live online 60 Hz claim. '
    'Known issue: online startup previously reported LINK ERROR E1 / invalid request 248; successful live startup and late join are not established for this build. '
    'Includes LOCAL/UZENET menu, B jump, foreground masks, blinking respawn protection and RAM-dependent music/SFX. '
    'All players need build 57. Retain JUMPNBMP.UZE including its SD asset trailer. '
    'Hardware requires matching rebuilt custom firmware; no new ESP binary is supplied. '
    'Details: /downloads/jumpnbump-57/README.txt; source: /downloads/jumpnbump-57/source.tar.gz; '
    'corresponding unchanged browser source: /downloads/jumpnbump-57/browser-source.tar.gz.'
)
assert all(sha(site / n) == h for n, h in shared.items()), 'Shared browser changed during staging'
result = store.update_official_rom(
    actor[0], 25, 'JNBBOT01', 57, "Jump'n Bump", '2026-10-30 build 57 (development)',
    'Four-rabbit platform combat. Local play and experimental online bot replacement. Requires SPI RAM. Development build; online startup has a known error.',
    notes, 'JUMPNBMP.UZE', target.name, len(blob), expected, 'local-deploy')
assert result['build'] == 57 and result['sha256'] == expected
unchanged = all(sha(site / n) == h for n, h in shared.items())
deployment = {'id': result['id'], 'build': result['build'], 'sha256': expected,
              'shared_browser_unchanged': unchanged, 'previous_build': old['build']}
(release / 'deployment.json').write_text(json.dumps(deployment, indent=2) + '\n')
print(json.dumps(deployment, indent=2))
