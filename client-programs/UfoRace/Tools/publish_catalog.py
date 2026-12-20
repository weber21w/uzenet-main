#!/usr/bin/env python3
"""Publish a verified staged release through the deployed catalog store.

Run over the site's existing maintenance connection. This reads only ROM
metadata and a founder ID, never account passwords or session secrets.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import sys


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('stage',type=Path)
    p.add_argument('--api-dir',type=Path,default=Path('/opt/uzenet/uzenet-api'))
    p.add_argument('--database',default='/var/lib/uzenet/accounts.db')
    p.add_argument('--rom-dir',type=Path,default=Path('/var/lib/uzenet/roms'))
    p.add_argument('--actor',type=int,required=True)
    p.add_argument('--update-id',type=int)
    p.add_argument('--expected-sha256')
    args=p.parse_args();sys.path.insert(0,str(args.api_dir))
    from account_store import AccountStore
    from app import UzeNetApplication
    stage=args.stage.resolve();m=json.loads((stage/'manifest.json').read_text())
    data=(stage/m['file_name']).read_bytes()
    assert len(data)==m['file_size'] and hashlib.sha256(data).hexdigest()==m['sha256']
    UzeNetApplication._validate_uze_blob(data)
    assert UzeNetApplication._validate_uzenet_release_identity(data,m['room_rom_id'],m['build'])
    validation=json.loads((stage/'validation.json').read_text())
    assert validation['host_regressions']=='passed' and validation['rom_packaging']=='passed'
    store=AccountStore.__new__(AccountStore);store.database_path=args.database
    with store.connect() as db:
        assert db.execute('SELECT 1 FROM account_founders WHERE user_id=?',(args.actor,)).fetchone()
    old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
    if old and old['sha256']==m['sha256'] and old['build']==m['build']:
        (stage/'published.json').write_text(json.dumps(old,indent=2)+'\n');print(json.dumps({'unchanged':True,'id':old['id']}));return
    if old:
        assert args.update_id==old['id'] and args.expected_sha256==old['sha256'], 'Catalog changed or update identity is missing'
        assert m['build']>old['build']
        assert validation['public_late_join_gp']=='passed'
    else:
        assert args.update_id is None and args.expected_sha256 is None
    before=stage/'catalog-before.json'
    with before.open('x') as f:json.dump({'room_rom_id':m['room_rom_id'],'previous':old},f,indent=2)
    target=args.rom_dir/('uforace-'+str(m['build'])+'-'+m['sha256'][:16]+'.uze')
    with target.open('xb') as f:f.write(data);f.flush();os.fsync(f.fileno())
    target.chmod(0o640);owner=args.rom_dir.stat();os.chown(target,owner.st_uid,owner.st_gid)
    try:
        if old:
            row=store.update_official_rom(args.actor,old['id'],m['room_rom_id'],m['build'],m['title'],m['version'],
                m['description'],m['release_notes'],m['file_name'],target.name,len(data),m['sha256'],'maintenance')
        else:
            row=store.create_official_rom(args.actor,m['room_rom_id'],m['build'],m['title'],m['version'],
                m['description'],m['release_notes'],m['file_name'],target.name,len(data),m['sha256'],'maintenance')
    except BaseException:
        target.unlink();raise
    (stage/'published.json').write_text(json.dumps(row,indent=2)+'\n')
    print(json.dumps({'id':row['id'],'room_rom_id':row['room_rom_id'],'build':row['build'],'sha256':row['sha256']}))


if __name__=='__main__':main()
