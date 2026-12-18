#!/usr/bin/env python3
"""Package explicit browser sources, immutable frontend and reviewed release."""
from pathlib import Path
import argparse
import hashlib
import io
import json
import sys
import tarfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from prepare_release import source_members, verify_source_archive


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--publication',type=Path)
    parser.add_argument('--server-source',type=Path,help='Exact source archive for a server-only update')
    parser.add_argument('--output',required=True,type=Path)
    args=parser.parse_args()
    if args.server_source:args.server_source=args.server_source.resolve()
    assert not args.output.exists(),'Choose a new payload archive'
    files={f'UzenetBrowser/{path.relative_to(ROOT)}':path for path in source_members()}
    files['UzenetBrowser/default/UZEBROWS.uze']=ROOT/'default/UZEBROWS.uze'
    if args.publication:
        publication=args.publication.resolve()
        manifest=json.loads((publication/'manifest.json').read_text())
        verify_source_archive(publication/'public/source.tar.gz')
        for name in ('manifest.json','card.html'):files['publication/'+name]=publication/name
        for name,digest in manifest['files'].items():
            path=publication/'public'/name
            assert hashlib.sha256(path.read_bytes()).hexdigest()==digest,name
            files['publication/public/'+name]=path
    else:
        assert args.server_source,'Supply --publication or --server-source'
        verify_source_archive(args.server_source)
        files['server-source.tar.gz']=args.server_source
        manifest=json.loads((ROOT/'official-rom.json').read_text())
    frontend=ROOT/'web-preview/frontend'
    meta=json.loads((frontend/'manifest.json').read_text())
    for name,digest in meta['public_files'].items():
        assert Path(name).name==name
        path=frontend/name
        assert hashlib.sha256(path.read_bytes()).hexdigest()==digest,name
        files['frontend/'+name]=path
    files['frontend/manifest.json']=frontend/'manifest.json'
    for name in ('bridge.py','uzeweb_gateway.py','baseline.json'):
        files['bridge/'+name]=ROOT/'web-preview/bridge'/name
    checks=[]
    with tarfile.open(args.output,'w:gz') as archive:
        for name,path in sorted(files.items()):
            assert path.is_file() and not path.is_symlink(),name
            assert not any(part.startswith('.') or part in ('node_modules','remote-baseline','backups') for part in path.relative_to(ROOT).parts),name
            blob=path.read_bytes()
            assert b'-----BEGIN '+b'PRIVATE KEY-----' not in blob and b'-----BEGIN '+b'RSA PRIVATE KEY-----' not in blob,name
            checks.append(hashlib.sha256(blob).hexdigest()+'  '+name+'\n')
            item=tarfile.TarInfo(name);item.size=len(blob);item.mode=0o644
            archive.addfile(item,io.BytesIO(blob))
        blob=''.join(checks).encode();item=tarfile.TarInfo('PAYLOAD_SHA256SUMS');item.size=len(blob);item.mode=0o644
        archive.addfile(item,io.BytesIO(blob))
    print(json.dumps({'file':str(args.output),'files':len(files),'bytes':args.output.stat().st_size,
                      'sha256':hashlib.sha256(args.output.read_bytes()).hexdigest(),'build':manifest['build']}))


if __name__=='__main__':main()
