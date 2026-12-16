#!/usr/bin/env python3
"""Publish the full-match-tested ROM through uzenet.us maintenance catalog APIs.

Run server-side with a staged release directory. Default is read-only preflight;
--publish installs only this title's assets, catalog entry, and download card.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import stat
import sys
import tempfile


def digest(data):
    return hashlib.sha256(data).hexdigest()


def atomic_file(path, data, mode=0o644):
    fd, name = tempfile.mkstemp(prefix='.' + path.name + '.', dir=path.parent)
    try:
        with os.fdopen(fd, 'wb') as output:
            os.fchmod(output.fileno(), mode)
            output.write(data)
            output.flush()
            os.fsync(output.fileno())
        os.replace(name, path)
    finally:
        Path(name).unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage', type=Path)
    parser.add_argument('--publish', action='store_true')
    args = parser.parse_args()
    stage = args.stage.resolve()
    manifest = json.loads((stage / 'manifest.json').read_text())
    assert manifest['room_rom_id'] == 'UZE8BALL' and manifest['build'] == 6
    assert manifest['directory'] == 'uze8ball-build6' and manifest['file_name'] == 'UZE8BALL.UZE'
    assert manifest['sha256'] == '4830782f650be8837711522de3e98d27a7cdca5f08163b0648b753b37c382279'
    public = stage / 'public'
    blob = (public / manifest['file_name']).read_bytes()
    assert digest(blob) == manifest['sha256'] and len(blob) == manifest['file_size'] == 61992
    for name, sha in manifest['files'].items():
        assert Path(name).name == name and digest((public / name).read_bytes()) == sha
    proof = json.loads((public / 'validation.json').read_text())
    assert proof['passed'] and proof['server'] == 'uzenet.us'
    assert proof['rom_sha256'] == manifest['sha256']
    assert proof['race_to'] == 1 and proof['controller_only'] and proof['state_writes'] == 0
    assert proof['stack_guard_bytes'] == 64
    assert len(proof['matched']) == 2 and len(proof['final']) == 2
    assert all(p['state'] == 13 and not p['error'] and p['over'] and max(p['wins']) == 1 for p in proof['final'])
    assert proof['final'][0]['wins'] == proof['final'][1]['wins']
    assert any(r[0]['foul'] == 0 for r in proof['racks']), 'Missing legal called-eight rack finish'
    assert proof['rack_scenarios'] == 'ordinary shot search'
    assert proof['videos_finalized'] and proof['all_shots_timing_passed']
    assert proof['shots'] and all(s['timing_passed'] for s in proof['shots'])
    analysis = json.loads((public / 'video-analysis.json').read_text())
    assert len(analysis) == 2 and all(v['passed'] and v['frames_checked'] > 1000 for v in analysis)
    assert all(v['frames_checked'] >= proof['emulated_fields'] - 2000 for v in analysis), 'Incomplete match recording'
    for video in analysis:
        assert not video['unexplained_pocket_core_change_frames']
        assert video['pocket_core_change_frames'] == video['reviewed_pocket_occlusion_frames']
        if video['reviewed_pocket_occlusion_frames']:
            evidence = video['pocket_review']
            assert digest((public / evidence['evidence']).read_bytes()) == evidence['evidence_sha256']

    for name in ('mouse-validation.json','title-validation.json','local-match-validation.json'):
        check=json.loads((public/name).read_text())
        assert check['passed'] and check['rom_sha256']==manifest['sha256']
        assert check['state_writes']==0 and check['watch_hits']==0

    sys.path.insert(0, '/opt/uzenet/uzenet-api')
    from account_store import AccountStore
    from app import UzeNetApplication
    UzeNetApplication._validate_uze_blob(blob)
    UzeNetApplication._validate_uzenet_release_identity(blob, 'UZE8BALL', 6)
    store = AccountStore.__new__(AccountStore)
    store.database_path = '/var/lib/uzenet/accounts.db'
    with store.connect() as db:
        actor = db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id "
                           "WHERE u.display_name='D3thAdd3r'").fetchone()
        assert actor, 'Expected existing maintenance publication actor'
        collision = db.execute('SELECT room_rom_id FROM official_roms WHERE lower(file_name)=lower(?)',
                               (manifest['file_name'],)).fetchone()
        assert not collision or collision[0] == 'UZE8BALL', 'Filename belongs to another title'
    old = store.get_official_rom_by_room_id('UZE8BALL', include_unpublished=True)
    previous_sha = 'd69bfedc557688cbe00fb5bf250c93b2c7f1b9334d0152bb1c2b553e57bae961'
    assert old and old['id'] == 43 and old['published'], 'Unexpected catalog entry'
    assert (old['build'], old['sha256']) in ((5, previous_sha), (6, manifest['sha256'])), 'Catalog changed'
    site = Path('/opt/uzenet/uzenet-site')
    page = site / 'roms.html'
    html = page.read_bytes()
    text = html.decode()
    anchor = ' <main class="narrow wide">\n'
    assert text.count(anchor) == 1
    assert 'id="uze8ball"' not in text or old, 'An unreviewed Uze8Ball download card exists'
    if not args.publish:
        print(json.dumps(dict(ready=True, existing_id=old['id'] if old else None,
                              sha256=manifest['sha256'], bytes=len(blob))))
        return

    before = stage / 'catalog-before.json'
    if not before.exists():
        atomic_file(before, json.dumps(dict(current=old, releases=store.list_official_rom_releases(old['id']) if old else []), indent=2).encode(), 0o600)
    if not (stage / 'roms-before.html').exists():
        atomic_file(stage / 'roms-before.html', html, 0o600)
    target = site / 'downloads' / manifest['directory']
    assert not target.is_symlink()
    if target.exists():
        for name, sha in manifest['files'].items():
            assert digest((target / name).read_bytes()) == sha
    else:
        temporary = Path(tempfile.mkdtemp(prefix='.uze8ball-build6-', dir=target.parent))
        try:
            for name in manifest['files']:
                shutil.copyfile(public / name, temporary / name)
                (temporary / name).chmod(0o644)
            temporary.chmod(0o755)
            os.rename(temporary, target)
        finally:
            if temporary.exists():
                shutil.rmtree(temporary)

    romdir = Path('/var/lib/uzenet/roms')
    rom = romdir / ('uze8ball-' + manifest['sha256'] + '.uze')
    if not rom.exists():
        atomic_file(rom, blob, 0o640)
        owner = romdir.stat()
        os.chown(rom, owner.st_uid, owner.st_gid)
    assert digest(rom.read_bytes()) == manifest['sha256']
    assert page.read_bytes() == html, 'Downloads page changed while staging'
    current = store.get_official_rom_by_room_id('UZE8BALL', include_unpublished=True)
    assert current == old, 'Catalog changed while staging'
    if old['build'] == 6:
        result = old
    else:
        result = store.update_official_rom(actor[0], 43, 'UZE8BALL', 6, manifest['title'],
                                          manifest['version'], manifest['description'], manifest['release_notes'],
                                          manifest['file_name'], rom.name, len(blob), manifest['sha256'], 'ssh-maintenance')
    assert result['published'] and result['sha256'] == manifest['sha256']
    card = (stage / 'card.html').read_text().replace('@ROM_ID@', str(result['id']))
    assert manifest['sha256'] in card and f'/api/roms/{result["id"]}/download' in card
    start = text.index('  <section class="card pageCard" id="uze8ball">')
    end = text.index('  </section>', start) + len('  </section>\n')
    assert previous_sha in text[start:end] or manifest['sha256'] in text[start:end]
    assert page.read_bytes() == html, 'Downloads page changed during publication'
    atomic_file(page, (text[:start] + card + text[end:]).encode(), stat.S_IMODE(page.stat().st_mode))
    updated = page.read_text()
    new_start = updated.index('  <section class="card pageCard" id="uze8ball">')
    new_end = updated.index('  </section>', new_start) + len('  </section>\n')
    assert text[:start] + text[end:] == updated[:new_start] + updated[new_end:]
    assert updated.count('id="uze8ball"') == 1
    releases = store.list_official_rom_releases(result['id'])
    history = json.loads(before.read_text())['releases']
    assert all(any(r['build'] == prior['build'] and r['sha256'] == prior['sha256']
                   for r in releases) for prior in history)
    assert any(r['build'] == 6 and r['sha256'] == manifest['sha256'] for r in releases)
    record = dict(published=True, id=result['id'], room_rom_id='UZE8BALL', build=6,
                  sha256=manifest['sha256'], bytes=len(blob),
                  history_preserved=True, other_cards_unchanged=True,
                  download=f'https://uzenet.us/api/roms/{result["id"]}/download',
                  page='https://uzenet.us/roms.html#uze8ball',
                  static_download='https://uzenet.us/downloads/uze8ball-build6/UZE8BALL.UZE')
    atomic_file(stage / 'published.json', json.dumps(record, indent=2).encode())
    print(json.dumps(record))


if __name__ == '__main__':
    main()
