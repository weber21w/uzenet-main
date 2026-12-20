#!/usr/bin/env python3
"""Preflight/publish a reviewed browser bundle through the retained API catalog.

Default: read-only preflight. --publish applies only this title and its featured
card. No credentials, account grants or service settings are changed.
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

def sha(data):return hashlib.sha256(data).hexdigest()

def atomic_file(path,data,mode=0o644):
    fd,name=tempfile.mkstemp(prefix='.'+path.name+'.',dir=path.parent)
    try:
        with os.fdopen(fd,'wb') as stream:
            os.fchmod(stream.fileno(),mode);stream.write(data);stream.flush();os.fsync(stream.fileno())
        os.replace(name,path)
    finally:Path(name).unlink(missing_ok=True)

def reviewed(stage):
    m=json.loads((stage/'manifest.json').read_text())
    assert m['room_rom_id']=='UZWEB001' and 1<=m['build']<=0xffffffff
    assert m['file_name']=='UZEBROWS.UZE' and m['directory']==f"uzenet-browser-build{m['build']}"
    assert re.fullmatch('[0-9a-f]{64}',m['sha256'])
    for name,digest in m['files'].items():
        assert Path(name).name==name and not (stage/'public'/name).is_symlink()
        assert sha((stage/'public'/name).read_bytes())==digest,name
    blob=(stage/'public'/m['file_name']).read_bytes()
    assert len(blob)==m['file_size'] and sha(blob)==m['sha256']
    assert blob[:6]==b'UZEBOX' and len(blob)>=61952
    size=struct.unpack_from('<I',blob,8)[0];dependency=struct.unpack_from('<I',blob,0x195)[0]
    assert 0<size<=61440 and len(blob)==61952+dependency and dependency>0
    assert blob[512+size:61952]==b'\xff'*(61440-size)
    assert zlib.crc32(blob[512:512+size])==struct.unpack_from('<I',blob,0x14e)[0]
    validation=json.loads((stage/'public/validation.json').read_text())
    assert validation['rom_sha256']==m['sha256'] and validation['release_checks_passed']
    assert validation['native_production']['passed'] and validation['native_production']['asset_loaded']==1
    card=(stage/'card.html').read_text()
    assert card.count('id="uzenet-browser"')==1 and '@ROM_ID@' in card
    assert m['sha256'] in card and m['directory'] in card
    return m,blob,card

def publish(stage,api_dir,database,rom_dir,site,actor,commit=False):
    m,blob,card=reviewed(stage)
    assert database.is_file() and rom_dir.is_dir() and site.is_dir(),'database, ROM directory and site must already exist'
    sys.path.insert(0,str(api_dir))
    from account_store import AccountStore
    from rom_identity import validate_uze_identity
    assert validate_uze_identity(blob,m['room_rom_id'],m['build'])
    # Avoid __init__/initialize and every credential/pepper path.
    store=AccountStore.__new__(AccountStore);store.database_path=str(database)
    with store.connect() as db:
        assert db.execute("SELECT 1 FROM account_founders f JOIN users u ON u.id=f.user_id WHERE f.user_id=? AND u.status='active'",(actor,)).fetchone(),'actor must be an existing active founder'
    old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
    history=store.list_official_rom_releases(old['id']) if old else []
    already=bool(old and old['sha256']==m['sha256'] and old['build']==m['build'])
    if not already:
        assert not store.find_official_rom_release_by_sha256(m['sha256']),'these bytes are already retained'
        assert not history or max(row['build'] for row in history)<m['build'],'increase build above every retained release'
    page=site/'roms.html';before=page.read_bytes();text=before.decode()
    existing=re.search(r'  <section class="card pageCard" id="uzenet-browser">.*?</section>',text,re.S)
    assert text.count('id="uzenet-browser"')==(1 if existing else 0),'unexpected browser card markup'
    assert re.search(r'<main\b[^>]*>',text),'downloads page has no main element'
    ready=dict(ready=True,already_current=already,existing_id=old['id'] if old else None,
               room_rom_id=m['room_rom_id'],build=m['build'],sha256=m['sha256'],bytes=len(blob))
    if not commit:return ready
    snapshot=stage/'catalog-before.json'
    if not snapshot.exists():atomic_file(snapshot,json.dumps(dict(current=old,releases=history),indent=2).encode(),0o600)
    if not (stage/'roms-before.html').exists():atomic_file(stage/'roms-before.html',before,0o600)
    destination=site/'downloads'/m['directory'];destination.parent.mkdir(parents=True,exist_ok=True)
    if destination.exists():
        for name,digest in m['files'].items():assert sha((destination/name).read_bytes())==digest,name
    else:
        temporary=Path(tempfile.mkdtemp(prefix='.'+m['directory']+'-',dir=destination.parent))
        try:
            for name in m['files']:
                shutil.copyfile(stage/'public'/name,temporary/name);(temporary/name).chmod(0o644)
            temporary.chmod(0o755);os.rename(temporary,destination)
        finally:
            if temporary.exists():shutil.rmtree(temporary)
    target=rom_dir/('uzenet-browser-'+m['sha256']+'.uze')
    if not target.exists():
        with target.open('xb') as stream:stream.write(blob);stream.flush();os.fsync(stream.fileno())
        target.chmod(0o640);owner=rom_dir.stat();os.chown(target,owner.st_uid,owner.st_gid)
    assert target.read_bytes()==blob,'stored cartridge differs from reviewed bundle'
    current=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
    assert current==old and page.read_bytes()==before,'catalog or page changed during staging'
    fields=(m['room_rom_id'],m['build'],m['title'],m['version'],m['description'],m['release_notes'],
            m['file_name'],target.name,len(blob),m['sha256'],'ssh-maintenance')
    if already:result=old
    elif old:result=store.update_official_rom(actor,old['id'],*fields)
    else:result=store.create_official_rom(actor,*fields)
    if not result['published']:result=store.set_official_rom_published(actor,result['id'],True,'ssh-maintenance')
    assert result['published'] and result['sha256']==m['sha256']
    rendered=card.replace('@ROM_ID@',str(result['id'])).rstrip()
    if existing:updated=text[:existing.start()]+rendered+text[existing.end():]
    else:
        opening=re.search(r'<main\b[^>]*>',text)
        updated=text[:opening.end()]+'\n'+rendered+text[opening.end():]
    assert page.read_bytes()==before,'downloads page changed during publication'
    if updated!=text:atomic_file(page,updated.encode())
    record=dict(published=True,id=result['id'],room_rom_id=m['room_rom_id'],build=m['build'],sha256=m['sha256'],
                bytes=len(blob),download=f"https://uzenet.us/api/roms/{result['id']}/download",release=f"https://uzenet.us/downloads/{m['directory']}/")
    atomic_file(stage/'published.json',json.dumps(record,indent=2).encode())
    return record

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('stage',type=Path);p.add_argument('--publish',action='store_true');p.add_argument('--actor',type=int,required=True)
    p.add_argument('--api-dir',type=Path,default=Path('/opt/uzenet/uzenet-api'))
    p.add_argument('--database',type=Path,default=Path('/var/lib/uzenet/accounts.db'))
    p.add_argument('--rom-dir',type=Path,default=Path('/var/lib/uzenet/roms'));p.add_argument('--site',type=Path,default=Path('/opt/uzenet/uzenet-site'))
    a=p.parse_args();print(json.dumps(publish(a.stage.resolve(),a.api_dir,a.database,a.rom_dir,a.site,a.actor,a.publish)))

if __name__=='__main__':main()
