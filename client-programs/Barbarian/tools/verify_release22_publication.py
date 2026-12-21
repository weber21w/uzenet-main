"""Check anonymous live downloads and catalog against the immutable stage."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import hashlib
import json
import urllib.request

S = Path(__file__).resolve().parents[1] / 'build/publication-20261125-build22'
D = S / 'barbarian-build22'
base = 'https://uzenet.us'
paths = ['/roms.html', '/downloads/', '/api/roms', '/api/roms/29/download']
paths += ['/downloads/barbarian-build22/' + p.name for p in D.iterdir() if p.is_file()]
def fetch(path):
    with urllib.request.urlopen(base + path, timeout=60) as r:
        return path, r.read(), dict(r.headers), r.status
with ThreadPoolExecutor(max_workers=4) as pool:
    results = list(pool.map(fetch, paths))
responses = {p: b for p, b, _, status in results if status == 200}
assert len(responses) == len(paths)
for remote, local in [('/roms.html', 'roms.html'), ('/downloads/', 'downloads-index.html')]:
    assert responses[remote] == (S / local).read_bytes(), remote
for p in D.iterdir():
    if p.is_file():
        assert responses['/downloads/barbarian-build22/' + p.name] == p.read_bytes(), p.name
assert responses['/api/roms/29/download'] == (D / 'BARBARIN.UZE').read_bytes()
catalog = json.loads(responses['/api/roms'])
def objects(value):
    if isinstance(value, dict):
        yield value
        for v in value.values():
            yield from objects(v)
    elif isinstance(value, list):
        for v in value:
            yield from objects(v)
row = next(x for x in objects(catalog) if x.get('room_rom_id') == 'BARBNET1')
assert row['id'] == 29 and row['build'] == 22 and row['published']
assert row['sha256'] == hashlib.sha256((D / 'BARBARIN.UZE').read_bytes()).hexdigest()
report = dict(passed=True, anonymous_https=True, catalog_id=29, catalog_build=22,
              exact_rom_bytes_preserved=True, downloads_pages_verified=True,
              responses={p: dict(bytes=len(b), sha256=hashlib.sha256(b).hexdigest(),
                                 content_type=h.get('Content-Type'), status=status)
                         for p, b, h, status in results})
(S / 'verified-publication.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
