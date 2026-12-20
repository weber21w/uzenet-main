#!/usr/bin/env python3
"""Check or apply the reviewed shared Room/Identity/API source integration.

Checks every source hash before changing any file. Writes preserve file mode
and line endings; originals are backed up inside this browser project. This
tool never installs services, grants account permissions, or edits a database.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import tempfile

ROOT=Path(__file__).resolve().parents[1]
ALLOWED={
    'uzenet-room/uzenet-room-server.h','uzenet-room/uzenet-room-server.c',
    'uzenet-identity/uzenet-permissions.h','uzenet-identity/uzenet-identity-server.c',
    'uzenet-api/account_store.py','uzenet-site/admin/admin.js','uzenet-site/account.js',
}
def sha(raw):return hashlib.sha256(raw).hexdigest()
def replace(path,raw,mode):
    name=None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent,prefix='.uzebrowser-',delete=False) as stream:
            name=stream.name;stream.write(raw);stream.flush();os.fsync(stream.fileno())
        os.chmod(name,mode);os.replace(name,path);name=None
    finally:
        if name:os.unlink(name)

def integrate(repo,integration,apply=False):
    repo=repo.resolve();integration=integration.resolve()
    manifest=json.loads((integration/'manifest.json').read_text())
    if manifest.get('tunnel')!=11 or manifest.get('permission')!='browser.use':
        raise ValueError('Unexpected integration contract')
    entries=manifest['files']
    if {entry['path'] for entry in entries}!=ALLOWED or len(entries)!=len(ALLOWED):
        raise ValueError('Unexpected shared source file list')
    changes=[]
    for entry in entries:
        relative=entry['path'];target=repo/relative
        staged=integration/'staged'/relative
        if target.is_symlink() or not target.resolve().is_relative_to(repo):
            raise ValueError('Shared target escapes repository: '+relative)
        if not staged.resolve().is_relative_to(integration/'staged'):
            raise ValueError('Staged source escapes integration: '+relative)
        before=target.read_bytes();after=staged.read_bytes()
        if sha(after)!=entry['after_sha256']:raise ValueError('Changed staged source: '+relative)
        current=sha(before)
        if current==entry['after_sha256']:continue
        if current!=entry['before_sha256']:raise ValueError('Source changed since review: '+relative)
        changes.append((target,relative,before,after,target.stat().st_mode&0o777))
    if not apply:
        print(f'Checked {len(entries)} files; {len(changes)} shared source updates pending')
        return len(changes)
    done=[]
    try:
        for target,relative,before,after,mode in changes:
            if target.read_bytes()!=before:raise ValueError('Source changed during apply: '+relative)
            backup=integration/'backups'/relative;backup.parent.mkdir(parents=True,exist_ok=True)
            if backup.exists() and backup.read_bytes()!=before:
                raise ValueError('Backup already holds a different source: '+relative)
            backup.write_bytes(before)
            replace(target,after,mode);done.append((target,before,after,mode))
    except BaseException:
        for target,before,after,mode in reversed(done):
            if target.read_bytes()==after:replace(target,before,mode)
        raise
    print(f'Applied {len(changes)} shared source updates; services and account grants unchanged')
    return len(changes)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--repo',type=Path,default=ROOT.parent)
    parser.add_argument('--integration',type=Path,default=ROOT/'integration')
    parser.add_argument('--apply',action='store_true')
    args=parser.parse_args()
    integrate(args.repo,args.integration,args.apply)
