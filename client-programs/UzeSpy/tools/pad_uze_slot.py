#!/usr/bin/env python3
"""Create the fixed 61,952-byte UZE file required by the global ROM updater."""
from __future__ import annotations
import argparse
from pathlib import Path
HEADER=512
MAX_PROGRAM=61440
PADDED=HEADER+MAX_PROGRAM

def main()->None:
    ap=argparse.ArgumentParser()
    ap.add_argument('input',type=Path)
    ap.add_argument('output',type=Path)
    a=ap.parse_args()
    data=a.input.read_bytes()
    if len(data)<HEADER or data[:6]!=b'UZEBOX': raise SystemExit('not a valid UZE file')
    program=int.from_bytes(data[8:12],'little')
    if not 0<program<=MAX_PROGRAM: raise SystemExit(f'invalid UZE program size {program}')
    used=HEADER+program
    if len(data)<used: raise SystemExit(f'truncated UZE: need {used} bytes, got {len(data)}')
    out=data[:used]+b'\xff'*(PADDED-used)
    if len(out)!=PADDED: raise SystemExit('UZE exceeds fixed updater slot')
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_bytes(out)
    print(f'program={program} bytes')
    print(f'fixed_slot={len(out)} bytes ({len(out)//512} sectors)')
if __name__=='__main__': main()
