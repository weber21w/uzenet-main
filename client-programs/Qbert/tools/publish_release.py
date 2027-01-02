#!/usr/bin/env python3
"""Preflight or publish the reviewed Qbert bundle to the existing Uzenet catalog.

No runtime, service configuration, credentials or other games are replaced.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import sys
import tempfile
import zlib

def sha(data):
    return hashlib.sha256(data).hexdigest()

def atomic(path,data,mode=0o644):
    fd,name=tempfile.mkstemp(prefix='.'+path.name+'.',dir=path.parent)
    try:
        with os.fdopen(fd,'wb') as stream:
            os.fchmod(stream.fileno(),mode)
            stream.write(data);stream.flush();os.fsync(stream.fileno())
        os.replace(name,path)
    finally:
        Path(name).unlink(missing_ok=True)

def publish(stage,actor,commit):
    manifest=json.loads((stage/'manifest.json').read_text())
    build=manifest['build']
    assert manifest['room_rom_id']=='QBERTN74' and isinstance(build,int) and build>0
    assert manifest['file_name']=='QBERT.UZE' and manifest['directory']==f'qbert-build{build}'
    public=stage/'public'
    for name,digest in manifest['files'].items():
        assert Path(name).name==name and not (public/name).is_symlink()
        assert sha((public/name).read_bytes())==digest,name
    blob=(public/'QBERT.UZE').read_bytes()
    assert sha(blob)==manifest['sha256'] and len(blob)==manifest['bytes']
    assert blob[:6]==b'UZEBOX'
    size=struct.unpack_from('<I',blob,8)[0]
    assert 0<size<=61440 and len(blob)==61952+struct.unpack_from('<I',blob,405)[0]
    assert blob[512+size:61952]==b'\xff'*(61440-size)
    assert zlib.crc32(blob[512:512+size])==struct.unpack_from('<I',blob,334)[0]
    validation=json.loads((public/'validation.json').read_text())
    assert validation['result']=='PASS' and validation['sha256']==manifest['sha256']
    assert validation['network']['stable_60hz'] and validation['web']['result']=='PASS'

    sys.path.insert(0,'/opt/uzenet/uzenet-api')
    from account_store import AccountStore
    from rom_identity import validate_uze_identity
    assert validate_uze_identity(blob,'QBERTN74',build)
    store=AccountStore.__new__(AccountStore)
    store.database_path='/var/lib/uzenet/accounts.db'
    with store.connect() as db:
        assert db.execute("SELECT 1 FROM account_founders f JOIN users u ON u.id=f.user_id WHERE u.id=? AND u.status='active'",(actor,)).fetchone()
    old=store.get_official_rom_by_room_id('QBERTN74',include_unpublished=True)
    already=bool(old and old['sha256']==manifest['sha256'] and old['build']==build)
    assert old is None or already or (old['build']<build and old['sha256']==manifest['previous_sha256']),'Qbert changed since this release was prepared'
    site=Path('/opt/uzenet/uzenet-site')
    page=site/'roms.html';before=page.read_bytes();text=before.decode()
    match=re.search(r'<main\b[^>]*>',text);assert match
    card=(stage/'card.html').read_text()
    assert card.count('id="qbert"')==1 and '@ROM_ID@' in card
    assert text.count('id="qbert"')<2
    print(json.dumps(dict(ready=True,already_current=already,build=build,sha256=manifest['sha256'],bytes=len(blob))))
    if not commit:return

    # Preserve existing page/catalog metadata for recovery. Public files never
    # contain the catalog snapshot, account data, credentials or server config.
    if not (stage/'roms-before.html').exists():atomic(stage/'roms-before.html',before,0o600)
    if not (stage/'catalog-before.json').exists():atomic(stage/'catalog-before.json',json.dumps(old,indent=2).encode(),0o600)
    destination=site/'downloads'/manifest['directory']
    if destination.exists():
        for name,digest in manifest['files'].items():assert sha((destination/name).read_bytes())==digest
    else:
        temp=Path(tempfile.mkdtemp(prefix='.'+manifest['directory']+'-',dir=site/'downloads'))
        try:
            for name in manifest['files']:
                shutil.copyfile(public/name,temp/name);(temp/name).chmod(0o644)
            temp.chmod(0o755);os.rename(temp,destination)
        finally:
            if temp.exists():shutil.rmtree(temp)
    romdir=Path('/var/lib/uzenet/roms')
    target=romdir/('qbert-'+manifest['sha256']+'.uze')
    if not target.exists():
        atomic(target,blob,0o640);owner=romdir.stat();os.chown(target,owner.st_uid,owner.st_gid)
    assert target.read_bytes()==blob
    assert page.read_bytes()==before and store.get_official_rom_by_room_id('QBERTN74',include_unpublished=True)==old
    if already:result=old
    elif old:
        result=store.update_official_rom(actor,old['id'],'QBERTN74',build,manifest['title'],manifest['version'],manifest['description'],manifest['release_notes'],'QBERT.UZE',target.name,len(blob),manifest['sha256'],'ssh-maintenance',channel='experimental',category='games')
    else:
        result=store.create_official_rom(actor,'QBERTN74',build,manifest['title'],manifest['version'],manifest['description'],manifest['release_notes'],'QBERT.UZE',target.name,len(blob),manifest['sha256'],'ssh-maintenance',channel='experimental',category='games')
    assert result['published'] and result['sha256']==manifest['sha256']
    rendered=card.replace('@ROM_ID@',str(result['id'])).rstrip()
    existing=re.search(r'  <section\b[^>]*\bid="qbert"[^>]*>.*?</section>',text,re.S)
    if existing:updated=text[:existing.start()]+rendered+text[existing.end():]
    else:updated=text[:match.end()]+'\n'+rendered+text[match.end():]
    assert page.read_bytes()==before,'Downloads page changed during publication'
    if updated!=text:atomic(page,updated.encode())
    record=dict(published=True,id=result['id'],build=build,sha256=manifest['sha256'],bytes=len(blob),runtime_files=['QBERT.UZE'],github=manifest['github'],play='https://uzenet.us/try/?rom=QBERTN74',download=f"https://uzenet.us/api/roms/{result['id']}/download",release='https://uzenet.us/downloads/'+manifest['directory']+'/',emulator_runtime_unchanged=True)
    atomic(stage/'published.json',json.dumps(record,indent=2).encode())
    print(json.dumps(record))

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage',type=Path)
    parser.add_argument('--actor',type=int,required=True)
    parser.add_argument('--publish',action='store_true')
    args=parser.parse_args();publish(args.stage.resolve(),args.actor,args.publish)
