#!/usr/bin/env python3
"""Build the dependency appended to the dedicated Mode-1 R.C. Pro-Am parent.

Layout is deliberately the same record model MegaBomber uses:
  record 0: parent UZE (added by packrom, not part of this file)
  record 1: one fixed 121-sector Mode-18 child UZE
  sector 242 of outer UZE: packed audio image
"""
from pathlib import Path
import argparse, struct
SECTOR=512
ROM_BYTES=512+60*1024
ROM_SECTORS=ROM_BYTES//SECTOR
assert ROM_BYTES==61952 and ROM_SECTORS==121

def read_uze(path:Path)->bytes:
    b=path.read_bytes()
    if len(b)<512 or b[:6]!=b'UZEBOX':
        raise SystemExit(f'{path}: not a UZE file')
    prog=struct.unpack_from('<I',b,8)[0]
    dep=struct.unpack_from('<I',b,0x195)[0]
    if prog>61440:
        raise SystemExit(f'{path}: program size {prog} exceeds 60K')
    if dep:
        raise SystemExit(f'{path}: child UZE must not contain a dependency')
    if len(b)>ROM_BYTES:
        raise SystemExit(f'{path}: child UZE exceeds one 121-sector record')
    return b+bytes([0xff])*(ROM_BYTES-len(b))

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--child',type=Path,required=True)
    ap.add_argument('--audio',type=Path,required=True)
    ap.add_argument('--output',type=Path,required=True)
    a=ap.parse_args()
    child=read_uze(a.child)
    audio=a.audio.read_bytes()
    if len(audio)%SECTOR:
        raise SystemExit('audio image must be sector aligned')
    out=child+audio
    if len(out)%SECTOR: raise AssertionError
    a.output.write_bytes(out)
    print(f'{a.output}: child {len(child)} bytes / {ROM_SECTORS} sectors, audio {len(audio)} bytes / {len(audio)//SECTOR} sectors')
    print(f'outer offsets: child sector {ROM_SECTORS}, audio sector {2*ROM_SECTORS}')
if __name__=='__main__': main()
