#!/usr/bin/env python3
"""Prove that a self-contained MegaBomber release contains its expected ROM records.

Both release editions use a dedicated Mode-1 BASE/title parent and store
MAP0..28 in the dependency. Compare executable bytes/CRC for the parent
because packrom repatches its header; dependency map records must match their
padded temporary UZEs byte-for-byte.
"""
from pathlib import Path
import argparse, struct

HEADER=512
MAX_PROG=61440
ROM_BYTES=HEADER+MAX_PROG
MAP_COUNT=29

def parse_uze(path: Path):
    b=path.read_bytes()
    if len(b)<HEADER or b[:6]!=b'UZEBOX':
        raise SystemExit(f'{path}: invalid UZE')
    prog=struct.unpack_from('<I',b,8)[0]
    dep=struct.unpack_from('<I',b,0x195)[0]
    crc=struct.unpack_from('<I',b,0x14e)[0]
    if prog>MAX_PROG or len(b)<HEADER+prog:
        raise SystemExit(f'{path}: invalid program size {prog}')
    payload=b[HEADER:HEADER+prog]
    return b,prog,dep,crc,payload

def padded_record(path: Path):
    b,prog,dep,crc,payload=parse_uze(path)
    if dep:
        raise SystemExit(f'{path}: map UZE unexpectedly has dependency')
    if len(b)>ROM_BYTES:
        raise SystemExit(f'{path}: map record too large')
    return b + b'\xff'*(ROM_BYTES-len(b))

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('release',type=Path)
    ap.add_argument('--maps-dir',type=Path,default=Path('.'))
    ap.add_argument('--map-prefix',required=True)
    ap.add_argument('--intro-parent',action='store_true')
    ap.add_argument('--parent-uze',type=Path)
    a=ap.parse_args()

    rel,rprog,rdep,rcrc,rpayload=parse_uze(a.release)
    parent=a.parent_uze if a.intro_parent else (a.maps_dir/f'{a.map_prefix}0.UZE')
    if a.intro_parent and parent is None:
        raise SystemExit('--parent-uze is required with --intro-parent')
    _,pprog,pdep,pcrc,ppayload=parse_uze(parent)
    if pdep:
        raise SystemExit(f'{parent}: parent source unexpectedly has dependency')
    if (rprog,rcrc,rpayload)!=(pprog,pcrc,ppayload):
        raise SystemExit(
            f'ERROR: {a.release} executable does not match {parent}: '
            f'prog {rprog}/{pprog}, crc {rcrc:08x}/{pcrc:08x}')

    if not rdep or len(rel)<ROM_BYTES+rdep:
        raise SystemExit(f'{a.release}: missing/truncated dependency')
    dep=rel[ROM_BYTES:ROM_BYTES+rdep]
    first=0 if a.intro_parent else 1
    for n in range(first,MAP_COUNT):
        off=(n-first)*ROM_BYTES
        got=dep[off:off+ROM_BYTES]
        want=padded_record(a.maps_dir/f'{a.map_prefix}{n}.UZE')
        if got!=want:
            raise SystemExit(f'ERROR: embedded map {n} in {a.release} != {a.map_prefix}{n}.UZE')

    print(f'Verified {a.release}: parent executable == {parent} (CRC {rcrc:08x})')
    if a.intro_parent:
        print(f'  embedded MAP0..28 records exactly match {a.map_prefix}0..28.UZE')
    else:
        print(f'  embedded legacy MAP1..28 records exactly match {a.map_prefix}1..28.UZE')

if __name__=='__main__': main()
