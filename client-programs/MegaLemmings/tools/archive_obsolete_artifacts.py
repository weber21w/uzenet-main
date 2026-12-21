#!/usr/bin/env python3
"""Archive retired backups/test ROM copies; preserve byte-exact restoration.

Default is inventory only. --apply verifies each compressed object before
removing its loose copy. --restore RELATIVE_PATH restores an archived file.
Active builds, publication ROMs, saves and EEPROM are excluded.
"""
import argparse
import gzip
import hashlib
import json
from pathlib import Path

ROOT=Path(__file__).resolve().parent.parent
ARCHIVE=ROOT/'default/archive'
INDEX=ARCHIVE/'files.json'

def checked(relative):
    p=(ROOT/relative).resolve()
    p.relative_to(ROOT)
    return p

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--apply',action='store_true')
    p.add_argument('--restore')
    a=p.parse_args()
    index=json.loads(INDEX.read_text()) if INDEX.exists() else {}
    if a.restore:
        target=checked(a.restore); key=target.relative_to(ROOT).as_posix()
        if target.exists(): p.error('restore target already exists')
        record=index[key]; raw=gzip.decompress(checked(record['object']).read_bytes())
        assert hashlib.sha256(raw).hexdigest()==record['sha256']
        target.parent.mkdir(parents=True,exist_ok=True); target.write_bytes(raw)
        print('Restored',key); return
    retired=['game.c.f7_before_digger_source','game.c.f7_before_faller_semantic',
             'game.c.f7candidate','game.c.faller_semantic_tmp','game.c.pass56',
             'game.c.pass63','game.c.pre65','game.h.pass56','megalemmings_config.h.pass56',
             'default/UzeLem.uze','default/UZELEM.DAT','default/UzeLem.elf',
             'default/UzeLem.hex','default/UzeLem.lss','default/UzeLem.map',
             'default/UzeLem.eep','default/cuzebox.exe',
             'host/megalemmings_host_test','host/megalemmings_host_test78',
             'host/uzelem_host_test','host/replay_trace']
    candidates=[checked(x) for x in retired if checked(x).is_file()]
    for folder in (ROOT/'default').iterdir():
        if folder.is_dir() and folder.name.endswith('validation'):
            candidates.extend(f for f in folder.rglob('*.uze') if f.is_file())
    total=0; packed=0
    for f in sorted(set(candidates)):
        f=checked(f.relative_to(ROOT)); key=f.relative_to(ROOT).as_posix()
        raw=f.read_bytes(); digest=hashlib.sha256(raw).hexdigest()
        object_path=ARCHIVE/'objects'/(digest+'.gz')
        zipped=gzip.compress(raw,compresslevel=6,mtime=0)
        total+=len(raw)
        if not object_path.exists(): packed+=len(zipped)
        print(key,len(raw),'->',len(zipped))
        if not a.apply: continue
        object_path.parent.mkdir(parents=True,exist_ok=True)
        if not object_path.exists(): object_path.write_bytes(zipped)
        assert hashlib.sha256(gzip.decompress(object_path.read_bytes())).hexdigest()==digest
        index[key]=dict(object=object_path.relative_to(ROOT).as_posix(),sha256=digest,bytes=len(raw))
        temp=INDEX.with_suffix('.tmp'); temp.write_text(json.dumps(index,indent=2)+'\n'); temp.replace(INDEX)
        f.unlink()
    print(json.dumps(dict(files=len(candidates),loose_bytes=total,new_archive_bytes=packed,
                          saved_bytes=total-packed,applied=a.apply)))

if __name__=='__main__': main()
