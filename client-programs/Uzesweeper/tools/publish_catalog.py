#!/usr/bin/env python3
"""Register a validated release through the deployed catalog store.

The browser dropdown and ROM updater use this catalog. Static download files
alone do not create a library entry. Run as the site's existing API service user
through the maintenance connection; no passwords or session secrets are read.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import sys


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('release',type=Path)
    p.add_argument('--manifest',type=Path,required=True)
    p.add_argument('--api-dir',type=Path,default=Path('/opt/uzenet/uzenet-api'))
    p.add_argument('--database',default='/var/lib/uzenet/accounts.db')
    p.add_argument('--rom-dir',type=Path,default=Path('/var/lib/uzenet/roms'))
    p.add_argument('--actor',type=int,required=True)
    p.add_argument('--replace-sha256',help='Explicit expected checksum of the existing catalog release')
    a=p.parse_args();sys.path.insert(0,str(a.api_dir))
    from account_store import AccountStore
    from app import UzeNetApplication
    m=json.loads(a.manifest.read_text())
    assert m['file_name']==Path(m['file_name']).name
    data=(a.release/m['file_name']).read_bytes()
    assert len(data)==m['file_size'] and hashlib.sha256(data).hexdigest()==m['sha256']
    UzeNetApplication._validate_uze_blob(data)
    marked=UzeNetApplication._validate_uzenet_release_identity(data,m['room_rom_id'],m['build'])
    if not marked:
        # The catalog API supports legacy ROMs without a UZROMID1 marker.
        # Verify this cartridge's actual START identity without modifying it.
        size=int.from_bytes(data[8:12],'little')
        assert b'\0\0\x01'+m['room_rom_id'].encode('ascii') in data[512:512+size]
    validation=json.loads((a.release/'validation.json').read_text())
    assert validation['passed'] and validation['rom_sha256']==m['sha256']
    store=AccountStore.__new__(AccountStore);store.database_path=a.database
    with store.connect() as db:
        assert db.execute('SELECT 1 FROM account_founders WHERE user_id=?',(a.actor,)).fetchone()
    old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
    if old and old['sha256']==m['sha256'] and old['build']==m['build']:
        if not old['published']:old=store.set_official_rom_published(a.actor,old['id'],True,'maintenance')
        print(json.dumps({'unchanged':True,'id':old['id'],'sha256':old['sha256']}));return
    if old:
        assert a.replace_sha256 and old['sha256']==a.replace_sha256,'Existing release differs; supply its explicitly reviewed --replace-sha256'
        assert m['build']>old['build'],'A replacement must increase the catalog build'
    assert not store.find_official_rom_release_by_sha256(m['sha256']),'Identical ROM already retained under another catalog entry'
    target=a.rom_dir/('uzesweeper-'+str(m['build'])+'-'+m['sha256'][:16]+'.uze')
    with target.open('xb') as f:f.write(data);f.flush();os.fsync(f.fileno())
    target.chmod(0o640)
    try:
        args=(m['room_rom_id'],m['build'],m['title'],m['version'],m['description'],m['release_notes'],m['file_name'],target.name,len(data),m['sha256'],'maintenance')
        if old:row=store.update_official_rom(a.actor,old['id'],*args)
        else:row=store.create_official_rom(a.actor,*args)
    except BaseException:
        target.unlink();raise
    print(json.dumps({'id':row['id'],'room_rom_id':row['room_rom_id'],'build':row['build'],'sha256':row['sha256'],'published':row['published'],'embedded_marker':marked}))


if __name__=='__main__':main()
