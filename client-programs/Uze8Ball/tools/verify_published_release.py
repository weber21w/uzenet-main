#!/usr/bin/env python3
"""Fetch all staged public release assets over HTTPS and verify exact hashes."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import urllib.request


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('stage', type=Path)
    a = p.parse_args()
    manifest = json.loads((a.stage / 'manifest.json').read_text())
    base = 'https://uzenet.us'

    def fetch(url):
        with urllib.request.urlopen(url, timeout=45) as response:
            assert response.status == 200
            return response.read()

    def check(item):
        name, expected = item
        data = fetch(f'{base}/downloads/{manifest["directory"]}/{name}')
        actual = hashlib.sha256(data).hexdigest()
        assert actual == expected, name
        return name, dict(status=200, bytes=len(data), sha256=actual)

    with ThreadPoolExecutor(max_workers=4) as pool:
        result = dict(pool.map(check, manifest['files'].items()))
    blob = fetch(base + '/api/roms/43/download')
    assert hashlib.sha256(blob).hexdigest() == manifest['sha256']
    assert len(blob) == manifest['file_size']
    result['catalog_download'] = dict(status=200, bytes=len(blob), sha256=manifest['sha256'])
    catalog = json.loads(fetch(base + '/api/roms'))
    entry = next(r for r in catalog['roms'] if r['id'] == 43)
    assert entry['build'] == manifest['build'] and entry['sha256'] == manifest['sha256']
    assert entry['room_rom_id'] == manifest['room_rom_id']
    result['catalog_lookup'] = dict(status=200, build=entry['build'], room_rom_id=entry['room_rom_id'])
    page = fetch(base + '/roms.html').decode()
    assert page.count('id="uze8ball"') == 1
    assert manifest['sha256'] in page and 'Requires 128 KiB SPI RAM' in page
    result['download_page'] = dict(status=200, card_present=True, spi_ram_requirement_present=True)
    (a.stage / 'public-verification.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(dict(verified_https=True, build=entry['build'], sha256=manifest['sha256'],
                          asset_count=len(manifest['files'])), indent=2))


if __name__ == '__main__':
    main()
