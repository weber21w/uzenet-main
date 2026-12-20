#!/usr/bin/env python3
"""Preflight/apply only browser defaults and the registered-account backfill.

No credentials or environment files are read. AccountStore is constructed
without __init__; only the reviewed permission migration is called directly.
"""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import os
import shutil
import sqlite3
import stat
import subprocess
import sys
import time
import urllib.request


def sha(path):return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def registered(db):
    query=("SELECT u.id FROM users u WHERE NOT EXISTS (SELECT 1 FROM user_permissions p "
           "WHERE p.user_id=u.id AND p.permission IN ('browser.guest','browser.guest.isolated')) "
           "AND NOT EXISTS (SELECT 1 FROM account_invites i WHERE i.user_id=u.id "
           "AND i.purpose='account' AND i.note='Guest device registration')")
    if db.execute("SELECT 1 FROM sqlite_master WHERE type='table' AND name='browser_guests'").fetchone():
        query+=" AND NOT EXISTS (SELECT 1 FROM browser_guests g WHERE g.user_id=u.id)"
    return {int(row[0]) for row in db.execute(query)}


def permissions(db):
    return set(tuple(row) for row in db.execute(
        'SELECT user_id,permission,granted_at FROM user_permissions'))


def inspect(db,actor):
    assert db.execute("SELECT 1 FROM account_founders f JOIN users u ON u.id=f.user_id "
                      "WHERE f.user_id=? AND u.status='active'",(actor,)).fetchone(), 'Active founder actor required'
    users=registered(db)
    granted={int(row[0]) for row in db.execute("SELECT user_id FROM user_permissions WHERE permission='browser.use'")}
    marker=db.execute("SELECT value FROM schema_meta WHERE key='browser_defaults_v1'").fetchone()
    return users,users-granted,bool(marker)


def atomic(source,target):
    temporary=target.with_name('.'+target.name+'.browser-defaults-new')
    shutil.copy2(source,temporary)
    old=target.stat();os.chown(temporary,old.st_uid,old.st_gid)
    temporary.chmod(stat.S_IMODE(old.st_mode))
    os.replace(temporary,target)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source',required=True,type=Path)
    parser.add_argument('--manifest',required=True,type=Path)
    parser.add_argument('--actor',required=True,type=int)
    parser.add_argument('--target',type=Path,default=Path('/opt/uzenet/uzenet-api/account_store.py'))
    parser.add_argument('--database',type=Path,default=Path('/var/lib/uzenet/accounts.db'))
    parser.add_argument('--release',type=Path,default=Path('/opt/uzenet/releases/browser-defaults-20261214'))
    parser.add_argument('--apply',action='store_true')
    args=parser.parse_args()
    metadata=json.loads(args.manifest.read_text())
    assert (metadata['permission'],metadata['migration'])==('browser.use','browser_defaults_v1')
    assert sha(args.source)==metadata['after_sha256'],'Staged source changed'
    before=sha(args.target)
    assert before in (metadata['before_sha256'],metadata['after_sha256']),'Installed source changed from reviewed baseline'
    with sqlite3.connect(args.database.resolve().as_uri()+'?mode=ro',uri=True) as db:
        users,missing,done=inspect(db,args.actor)
    print(json.dumps({'ready':True,'registered_accounts':len(users),'missing_explicit_grants':len(missing),
                      'migration_applied':done,'source_current':before==metadata['after_sha256']}),flush=True)
    if not args.apply:return
    assert os.geteuid()==0,'Apply on the server as root'
    if done and before==metadata['after_sha256']:
        print('Already applied; later permission revocations are preserved');return
    assert not done,'Inspect the existing migration state before replacing an older source'
    assert not args.release.exists(),'Choose a new maintenance release path'
    args.release.mkdir(parents=True,mode=0o700)
    backup=args.release/'account_store.before.py';shutil.copy2(args.target,backup)
    current=args.release/'account_store.after.py';shutil.copy2(args.source,current)
    for path in (backup,current):path.chmod(0o600)
    sys.path.insert(0,str(args.target.parent))
    spec=importlib.util.spec_from_file_location('browser_default_policy',args.source)
    module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
    assert 'browser.use' in module.DEFAULT_PERMISSIONS
    store=module.AccountStore.__new__(module.AccountStore);store.database_path=str(args.database)
    assert subprocess.check_output(['systemctl','is-active','uzenet-api'],text=True).strip()=='active'
    # Stop registration before taking the snapshot: an old in-flight handler
    # must not create a ten-permission account after this one-time backfill.
    committed=False;installed=False
    try:
        subprocess.run(['systemctl','stop','uzenet-api'],check=True)
        assert sha(args.target)==before,'Source changed before API stop'
        with store.connect() as db:
            db.execute('BEGIN IMMEDIATE')
            users,missing,done=inspect(db,args.actor)
            assert not done
            previous=permissions(db)
            statuses=list(map(tuple,db.execute('SELECT id,status FROM users ORDER BY id')))
            (args.release/'grants-before.json').write_text(json.dumps({
                'new_grant_user_ids':sorted(missing),'registered_accounts':len(users),
                'source_before_sha256':before,'source_after_sha256':metadata['after_sha256']},indent=2)+'\n')
            (args.release/'grants-before.json').chmod(0o600)
            atomic(args.source,args.target);installed=True
            count=store._migrate_browser_defaults(db,args.actor,'ssh-maintenance')
            assert count==len(missing),(count,len(missing))
            after=permissions(db);added=after-previous
            assert previous<=after,'An existing permission changed'
            assert {uid for uid,permission,_ in added}==missing
            assert all(permission=='browser.use' for _,permission,_ in added)
            assert list(map(tuple,db.execute('SELECT id,status FROM users ORDER BY id')))==statuses
            assert not inspect(db,args.actor)[1],'A registered account is missing browser.use'
        committed=True
        subprocess.run(['systemctl','start','uzenet-api'],check=True)
        deadline=time.monotonic()+30
        while True:
            try:
                with urllib.request.urlopen('http://127.0.0.1:5000/api/health',timeout=3) as response:
                    if response.status==200:break
            except OSError:pass
            if time.monotonic()>deadline:raise RuntimeError('API health failed')
            time.sleep(.5)
        with store.connect() as db:
            users,missing,done=inspect(db,args.actor)
            assert done
        assert sha(args.target)==metadata['after_sha256'],'Installed source changed during restart'
        receipt={'applied':True,'registered_accounts':len(users),'new_explicit_grants':count,
                 'post_restart_missing_permissions':len(missing),
                 'migration':'browser_defaults_v1','permission':'browser.use',
                 'source_sha256':sha(args.target),'api_health':200,
                 'future_admin_revocations_preserved':True,'guests_excluded':True}
        (args.release/'applied.json').write_text(json.dumps(receipt,indent=2)+'\n')
        (args.release/'applied.json').chmod(0o600)
        print(json.dumps(receipt),flush=True)
    except BaseException:
        if installed:atomic(backup,args.target)
        subprocess.run(['systemctl','restart','uzenet-api'],check=False)
        print('Previous API source restored; committed browser grants retained' if committed else
              'Previous API source restored; permission transaction rolled back',file=sys.stderr)
        raise


if __name__=='__main__':main()
