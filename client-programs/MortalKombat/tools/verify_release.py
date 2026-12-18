"""Verify the public catalog and every byte of a deployed Mortal Kombat ROM."""
import hashlib
import json
import sys
import urllib.request
from datetime import datetime, timezone
from pathlib import Path

stage = Path(sys.argv[1]).resolve()
m = json.loads((stage / 'manifest.json').read_text())
base = 'https://uzenet.us'
lookup = base + '/api/roms/by-id/' + m['room_rom_id'].encode().hex().upper()
with urllib.request.urlopen(lookup, timeout=60) as response:
    public = json.load(response)['rom']
assert public['id'] == 24 and public['published']
for key in ('build', 'sha256', 'room_rom_id'):
    assert public[key] == m[key], (key, public[key], m[key])
assert public['file_size'] == m['size']
with urllib.request.urlopen(base + '/api/roms', timeout=60) as response:
    catalog = json.load(response)['roms']
listed = [item for item in catalog if item['id'] == 24]
assert len(listed) == 1 and listed[0]['build'] == m['build']
assert listed[0]['sha256'] == m['sha256']
digest = hashlib.sha256()
size = 0
with urllib.request.urlopen(base + public['download_url'], timeout=60) as response:
    while chunk := response.read(1024 * 1024):
        digest.update(chunk)
        size += len(chunk)
assert size == m['size'] and digest.hexdigest() == m['sha256']
report = dict(passed=True, catalog_visible=True, verified_at=datetime.now(timezone.utc).isoformat(),
    build=m['build'], sha256=digest.hexdigest(), bytes=size,
    url=base + public['download_url'], public=public)
(stage / 'public-verification.json').write_text(json.dumps(report, indent=2))
print(json.dumps({k: v for k, v in report.items() if k != 'public'}))
