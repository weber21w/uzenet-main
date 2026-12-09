#!/usr/bin/env python3
from __future__ import annotations
import argparse, json
from pathlib import Path


def load(path: Path) -> dict:
    data=json.loads(path.read_text(encoding='utf-8'))
    rid=data.get('room_rom_id')
    if not isinstance(rid,str): raise SystemExit('room_rom_id must be a string')
    try: raw=rid.encode('ascii')
    except UnicodeEncodeError: raise SystemExit('room_rom_id must be ASCII')
    if len(raw)!=8 or any(c<0x20 or c>0x7e for c in raw):
        raise SystemExit('room_rom_id must be exactly 8 printable ASCII bytes')
    build=data.get('build')
    if not isinstance(build,int) or isinstance(build,bool) or build<1 or build>0xffffffff:
        raise SystemExit('build must be an integer from 1 through 4294967295')
    name=data.get('file_name')
    if not isinstance(name,str) or not name or Path(name).name != name:
        raise SystemExit('file_name must be a basename')
    title=data.get('title')
    if not isinstance(title,str) or not title.strip():
        raise SystemExit('title is required')
    return data


def main():
    ap=argparse.ArgumentParser(description='Validate/read official-rom.json')
    ap.add_argument('metadata', type=Path)
    ap.add_argument('--field', required=True)
    args=ap.parse_args()
    data=load(args.metadata)
    if args.field not in data: raise SystemExit(f'missing field: {args.field}')
    value=data[args.field]
    if isinstance(value,(dict,list)): print(json.dumps(value,separators=(',',':')))
    else: print(value)

if __name__=='__main__': main()
