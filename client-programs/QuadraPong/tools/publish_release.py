#!/usr/bin/env python3
"""Server-side preflight/publication of an exact, reviewed QuadraPong release.

Uses the site's retained, audited catalog methods over maintenance SSH. Does
not require account credentials, change service configuration, or rebuild ROMs.
Run on uzenet.us with the staged directory; add --publish after preflight.
"""
import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import shutil
import sys
import tempfile


def digest(data):
    return hashlib.sha256(data).hexdigest()


def atomic_file(path, data, mode=0o644):
    fd, tmp = tempfile.mkstemp(prefix='.'+path.name+'.', dir=path.parent)
    try:
        with os.fdopen(fd, 'wb') as f:
            os.fchmod(f.fileno(), mode);f.write(data);f.flush();os.fsync(f.fileno())
        os.replace(tmp, path)
    finally:
        Path(tmp).unlink(missing_ok=True)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('stage', type=Path)
    p.add_argument('--publish', action='store_true')
    args=p.parse_args();stage=args.stage.resolve()
    m=json.loads((stage/'manifest.json').read_text())
    assert m['room_rom_id']=='QPONG002' and m['build']==3
    assert m['previous_build']==2 and m['previous_sha256']=='801e89c89362b506a9b2ba15c3f626ec364eee5a1327a668394ee786c1b03c47'
    assert m['sha256']=='34fa037738e6ff1fc0c80a4f1d719bbc0cd845c28973ada37cdd660d34d5fed7'
    public=stage/'public';blob=(public/m['file_name']).read_bytes()
    assert digest(blob)==m['sha256'] and len(blob)==m['file_size']==79580
    for name,sha in m['files'].items():
        assert Path(name).name==name and digest((public/name).read_bytes())==sha,name
    v=json.loads((public/'validation.json').read_text())
    assert v['rom_sha256']==m['sha256'] and v['host_checks_passed']
    assert v['four_emulators']['passed'] and v['four_emulators']['matches']==11
    assert v['four_emulators']['uart_overruns']==0
    assert v['four_emulators']['rom_sha256']==m['sha256']
    assert all(c['rom_sha256']==m['sha256'] for c in v['four_emulators']['cases'])
    assert v['bot_motion']['passed'] and v['bot_motion']['rom_sha256']==m['sha256']
    assert v['bot_motion']['after']['stationary_reversals']==0
    assert v['bot_tuning']['bot_speed_pixels_per_field']==4
    assert all(c['missed_simulation_fields']==[0]*4 and c['converged'] for c in v['four_emulators']['cases'])
    assert v['avr_authority_fixture']['fixture']['fixture_overruns']==0
    assert v['authority_protocol']==4 and v['audio']['emulator']['passed']
    assert v['audio']['emulator']['underruns']==0
    assert all(all(s['audio_underruns']==0 for s in c['states']) for c in v['four_emulators']['cases'])
    proof=json.loads((public/'source-reproduction.json').read_text())
    assert proof['passed'] and proof['rom_sha256']==m['sha256']
    sys.path.insert(0,'/opt/uzenet/uzenet-api')
    from account_store import AccountStore
    from app import UzeNetApplication
    UzeNetApplication._validate_uze_blob(blob)
    UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
    store=AccountStore.__new__(AccountStore)
    store.database_path='/var/lib/uzenet/accounts.db'
    with store.connect() as db:
        actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
        assert actor,'Publication actor must be the existing account founder'
    old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
    assert old and old['id']==38 and old['published'], 'Expected the existing published QuadraPong entry'
    already=old['sha256']==m['sha256'] and old['build']==m['build']
    assert already or (old['sha256']==m['previous_sha256'] and old['build']==m['previous_build']), 'Catalog changed; review before replacing'
    history=store.list_official_rom_releases(old['id'])
    assert already or max(r['build'] for r in history)<m['build'], 'Build number is already retained'
    site=Path('/opt/uzenet/uzenet-site');page=site/'roms.html'
    html=page.read_bytes();text=html.decode()
    match=re.search(r'  <section class="card pageCard" id="quadrapong">.*?</section>',text,re.S)
    assert match and text.count('id="quadrapong"')==1
    assert m['previous_sha256'] in match.group() or m['sha256'] in match.group()
    card=(stage/'card.html').read_text().replace('@ROM_ID@',str(old['id'])).rstrip()
    assert m['directory']=='quadrapong-build3' and m['file_name']=='QUADPONG.UZE'
    assert m['sha256'] in card and f'/api/roms/{old["id"]}/download' in card
    if not args.publish:
        print(json.dumps(dict(ready=True,existing_id=old['id'] if old else None,build=m['build'],sha256=m['sha256'],bytes=len(blob))))
        return
    # Only this title changes. Retained release rows/files provide rollback;
    # keep a scoped metadata snapshot instead of copying the whole account DB.
    backup=stage/'catalog-before.json'
    if not backup.exists():
        snapshot=dict(current=old,release_history=history)
        atomic_file(backup,json.dumps(snapshot,indent=2).encode(),mode=0o600)
    if not (stage/'roms-before.html').exists():atomic_file(stage/'roms-before.html',html)
    target=site/'downloads'/m['directory']
    if target.exists():
        for name,sha in m['files'].items():assert digest((target/name).read_bytes())==sha
    else:
        tmp=Path(tempfile.mkdtemp(prefix='.'+m['directory']+'-',dir=target.parent))
        try:
            for name in m['files']:
                shutil.copyfile(public/name,tmp/name);(tmp/name).chmod(0o644)
            tmp.chmod(0o755);os.rename(tmp,target)
        finally:
            if tmp.exists():shutil.rmtree(tmp)
    romdir=Path('/var/lib/uzenet/roms');rom=romdir/('quadrapong-'+m['sha256']+'.uze')
    if not rom.exists():
        with rom.open('xb') as f:f.write(blob);f.flush();os.fsync(f.fileno())
        rom.chmod(0o640);owner=romdir.stat();os.chown(rom,owner.st_uid,owner.st_gid)
    assert digest(rom.read_bytes())==m['sha256']
    current=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
    assert current['sha256']==old['sha256'] and current['build']==old['build'], 'Catalog changed during staging'
    assert page.read_bytes()==html,'Downloads page changed during staging'
    if not already:
        assert not store.find_official_rom_release_by_sha256(m['sha256'])
        result=store.update_official_rom(actor[0],old['id'],m['room_rom_id'],m['build'],m['title'],m['version'],
            m['description'],m['release_notes'],m['file_name'],rom.name,len(blob),m['sha256'],'ssh-maintenance')
    else:result=old
    assert result['published'] and result['sha256']==m['sha256']
    card=(stage/'card.html').read_text().replace('@ROM_ID@',str(result['id'])).rstrip()
    assert m['sha256'] in card and f'/api/roms/{result["id"]}/download' in card
    new=text[:match.start()]+card+text[match.end():]
    assert page.read_bytes()==html,'Downloads page changed during publication'
    if new!=text:atomic_file(page,new.encode())
    record=dict(published=True,id=result['id'],room_rom_id=m['room_rom_id'],build=m['build'],
        sha256=m['sha256'],bytes=len(blob),download=f'https://uzenet.us/api/roms/{result["id"]}/download',
        release=f'https://uzenet.us/downloads/{m["directory"]}/')
    atomic_file(stage/'published.json',json.dumps(record,indent=2).encode())
    print(json.dumps(record))


if __name__=='__main__':main()
