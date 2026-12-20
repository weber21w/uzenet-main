#!/usr/bin/env python3
"""Compose a new build tree from verified production sources and browser delta."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil

MODULES=('uzenet-room','uzenet-identity','uzenet-audit','uzenet-unfs','uzenet-common','custom-firmware')
LIVE={
    'uzenet-api/account_store.py':'/opt/uzenet/uzenet-api/account_store.py',
    'uzenet-site/admin/admin.js':'/opt/uzenet/uzenet-site/admin/admin.js',
    'uzenet-site/account.js':'/opt/uzenet/uzenet-site/account.js',
}
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline',required=True,type=Path)
    parser.add_argument('--payload',required=True,type=Path)
    parser.add_argument('--output',required=True,type=Path)
    args=parser.parse_args();manifest=json.loads((args.payload/'overlay-manifest.json').read_text())
    if args.output.exists():raise RuntimeError('Candidate path already exists')
    for entry in manifest['files']:
        relative=entry['path'];source=Path(LIVE[relative]) if relative in LIVE else args.baseline/relative
        if sha(source)!=entry['before_sha256']:raise RuntimeError('Production source changed: '+relative)
        if sha(args.payload/'shared'/relative)!=entry['after_sha256']:raise RuntimeError('Uploaded overlay changed: '+relative)
    args.output.mkdir(parents=True)
    copied={}
    for module in MODULES:
        source=args.baseline/module
        if not source.is_dir():raise RuntimeError('Missing production dependency: '+module)
        for path in source.rglob('*'):
            if not path.is_file() or path.is_symlink() or path.suffix not in {'.c','.h','.inc','.s','.S'} and path.name!='Makefile':continue
            relative=path.relative_to(args.baseline)
            if set(relative.parts)&{'.git','.venv','node_modules','__pycache__'}:continue
            target=args.output/relative;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)
            copied[relative.as_posix()]=sha(target)
    for entry in manifest['files']:
        target=args.output/entry['path'];target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(args.payload/'shared'/entry['path'],target)
        assert sha(target)==entry['after_sha256']
    (args.output/'BROWSER_OVERLAY.json').write_text(json.dumps(manifest,indent=2)+'\n')
    (args.output/'BASE_SOURCE_SHA256.json').write_text(json.dumps(copied,indent=2)+'\n')
    print(f'Composed browser candidate from {len(copied)} production source files and {len(manifest["files"])} reviewed changes')
if __name__=='__main__':main()
