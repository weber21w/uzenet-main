#!/usr/bin/env python3
"""Package only reviewed browser/source/release files, never workspace secrets."""
import argparse
import gzip
import hashlib
import io
from pathlib import Path
import re
import tarfile

ROOT=Path(__file__).resolve().parents[1]
SUFFIXES={'.c','.h','.inc','.s','.S','.py','.cjs','.json','.md','.rst','.txt','.service','.x','.cpp','.properties'}
SKIP={'.git','.aws','.ssh','.agents','.codex','.venv','node_modules','__pycache__','backups'}
def digest(raw):return hashlib.sha256(raw).hexdigest()
def entries(publication):
    result={}
    def add(path,name):
        if path.is_symlink() or not path.resolve().is_relative_to(ROOT):raise ValueError('Refusing source link '+str(path))
        raw=path.read_bytes()
        if re.search(rb'-----BEGIN [A-Z ]*PRIVATE KEY-----\s+[A-Za-z0-9+/=]{32,}',raw):raise ValueError('Private key material in '+str(path))
        result[name]=raw
    for name in ('Makefile','README.md','gameinfo.properties','official-rom.json'):
        add(ROOT/name,'UzenetBrowser/'+name)
    for directory in ('firmware','sdk','server','tests','tools','integration'):
        for path in sorted((ROOT/directory).rglob('*')):
            relative=path.relative_to(ROOT)
            if not path.is_file() or set(relative.parts)&SKIP:continue
            if path.suffix not in SUFFIXES and path.name not in ('Makefile','COPYING'):continue
            add(path,'UzenetBrowser/'+relative.as_posix())
    add(ROOT/'default/UZEBROWS.uze','UzenetBrowser/default/UZEBROWS.uze')
    add(ROOT/'default/Makefile','UzenetBrowser/default/Makefile')
    for path in sorted((ROOT/'deployment').glob('*.py')):
        add(path,'UzenetBrowser/deployment/'+path.name)
    add(ROOT/'deployment/README.md','UzenetBrowser/deployment/README.md')
    add(ROOT/'deployment/overlay-manifest.json','overlay-manifest.json')
    add(ROOT/'deployment/production-overlay.patch','production-overlay.patch')
    for path in sorted((ROOT/'deployment/overlay').rglob('*')):
        if path.is_file():add(path,'shared/'+path.relative_to(ROOT/'deployment/overlay').as_posix())
    if not (publication/'manifest.json').is_file():raise ValueError('Publication stage is not ready')
    for path in sorted(publication.rglob('*')):
        if path.is_file():add(path,'publication/'+path.relative_to(publication).as_posix())
    return result
def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('output',type=Path)
    parser.add_argument('--publication',type=Path,default=ROOT/'default/release-build1-final');args=parser.parse_args()
    files=entries(args.publication.resolve());files['PAYLOAD_SHA256SUMS']=''.join(digest(raw)+'  '+name+'\n' for name,raw in sorted(files.items())).encode()
    args.output.parent.mkdir(parents=True,exist_ok=True)
    with args.output.open('xb') as stream,gzip.GzipFile(fileobj=stream,mode='wb',filename='',mtime=0) as compressed,tarfile.open(fileobj=compressed,mode='w') as tar:
        for name,raw in sorted(files.items()):
            info=tarfile.TarInfo(name);info.size=len(raw);info.mode=0o644;tar.addfile(info,io.BytesIO(raw))
    print(f'Packaged {len(files)} explicitly selected files: {args.output}; SHA256 {digest(args.output.read_bytes())}')
if __name__=='__main__':main()
