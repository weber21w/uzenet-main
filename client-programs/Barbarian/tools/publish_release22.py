"""Server-side release 22 preflight; --publish installs the verified stage."""
from pathlib import Path
import hashlib
import json
import os
import shutil
import sqlite3
import sys

S = Path(sys.argv[1]).resolve()
D = S / 'barbarian-build22'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
m = json.loads((D / 'release.json').read_text())
for line in (D / 'SHA256SUMS.txt').read_text().splitlines():
    digest, name = line.split('  ', 1)
    assert Path(name).name == name and sha(D / name) == digest, name
assert m['catalog_build'] == 22 and m['catalog_id'] == 29
sys.path.insert(0, '/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
for row in m['editions'].values():
    blob = (D / row['filename']).read_bytes()
    UzeNetApplication._validate_uze_blob(blob)
    # These already-tested ROMs predate UZROMID1. They use their original
    # BARBNET1 + per-edition compatibility hash; do not patch their bytes.
    assert not UzeNetApplication._validate_uzenet_release_identity(blob, 'BARBNET1', 22)
    assert blob[1355:1363] == b'BARBNET1'
    assert sha(D / row['filename']) == row['sha256']
s = AccountStore.__new__(AccountStore)
s.database_path = '/var/lib/uzenet/accounts.db'
old = s.get_official_rom_by_room_id('BARBNET1', include_unpublished=True)
assert old and old['id'] == 29 and old['published']
assert old['build'] == 21 and old['sha256'] == 'e234e6b298a0453bc88c973f854e9c75b38b0641ca23d1faacbe8398f999485f', 'Catalog changed; no mutation performed'
assert max(r['build'] for r in s.list_official_rom_releases(29)) == 21
roms = Path('/var/lib/uzenet/roms')
assert sha(roms / old['stored_name']) == old['sha256']
site = Path('/opt/uzenet/uzenet-site')
for page, before in [('roms.html', 'roms-before.html'), ('downloads/index.html', 'downloads-before.html')]:
    assert sha(site / page) == sha(S / before), 'Website changed; no mutation performed'
destination = site / 'downloads/barbarian-build22'
assert not destination.exists(), 'Release directory already exists'
target = roms / ('barbarian-' + m['editions']['original']['sha256'] + '.uze')
assert not target.exists()
with s.connect() as db:
    actor = db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor, 'Publishing account not found'
print(json.dumps(dict(ready=True, catalog_id=29, build=22, editions=m['editions'], source_sha256=m['source_sha256'])), flush=True)
if '--publish' not in sys.argv:
    raise SystemExit(0)

backup = S / 'accounts-before.db'
with backup.open('xb'):
    pass
backup.chmod(0o600)
with sqlite3.connect(s.database_path) as src, sqlite3.connect(backup) as dst:
    src.backup(dst)
(S / 'catalog-before.json').write_text(json.dumps(old, indent=2) + '\n')
shutil.copytree(D, destination)
for p in destination.rglob('*'):
    p.chmod(0o755 if p.is_dir() else 0o644)
destination.chmod(0o755)
assert all(sha(destination / p.name) == sha(p) for p in D.iterdir() if p.is_file())
with target.open('xb') as f:
    f.write((D / 'BARBARIN.UZE').read_bytes())
target.chmod(0o640)
owner = roms.stat()
os.chown(target, owner.st_uid, owner.st_gid)

def replace_page(source, dest):
    tmp = dest.with_name(dest.name + '.barbarian-build22.tmp')
    with tmp.open('xb') as f:
        f.write(source.read_bytes())
        f.flush()
        os.fsync(f.fileno())
    stat = dest.stat()
    os.chown(tmp, stat.st_uid, stat.st_gid)
    tmp.chmod(stat.st_mode & 0o777)
    os.replace(tmp, dest)

replace_page(S / 'roms.html', site / 'roms.html')
replace_page(S / 'downloads-index.html', site / 'downloads/index.html')
description = ('Barbarian for Uzebox: local and UzeNet play, scrolling stages, three resident music tracks and 24 sound effects. '
               'Full blood and decapitation edition. Requires SD card and 128 KiB SPI RAM. '
               'Copy only BARBARIN.UZE to the SD root. Censored edition: https://uzenet.us/downloads/barbarian-build22/BARBCENS.UZE')
notes = ('Build 22: resident music removes gameplay music SD reads; continuous approximately 15.734 kHz audio includes VSYNC. '
         'Corrected Amiga-derived animation, attack, roll, jump, round-clock and contact rules; restored neck-swing and immediate defeat laughter. '
         'Optimized assembly rendering/audio, video-owned UART flow control, synchronized Back/Quit and no EEPROM. '
         'Both editions are single padded UZE files with embedded assets. Full edition: BARBARIN.UZE; public-display edition without blood/decapitation: BARBCENS.UZE. '
         'Keep filenames; both players must use the same edition and release. '
         'Packaged gameplay/audio/sync and paired-network emulator checks passed; physical hardware remains untested. '
         'Full original-game fidelity and public Internet performance are not certified. '
         'Notes, source and verification: https://uzenet.us/downloads/barbarian-build22/README.txt; '
         'source: https://uzenet.us/downloads/barbarian-build22/source.zip')
result = s.update_official_rom(actor[0], 29, 'BARBNET1', 22, 'Barbarian', '2026-11-25 release build 22',
    description, notes, 'BARBARIN.UZE', target.name, target.stat().st_size, sha(target), 'local-deploy')
assert result['published'] and result['sha256'] == m['editions']['original']['sha256']
assert len(s.list_official_rom_releases(29)) >= 22
assert sha(site / 'roms.html') == sha(S / 'roms.html')
assert sha(site / 'downloads/index.html') == sha(S / 'downloads-index.html')
(S / 'published.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(dict(published=True, id=29, build=22, sha256=result['sha256'],
    downloads_url='https://uzenet.us/roms.html#barbarian')))
