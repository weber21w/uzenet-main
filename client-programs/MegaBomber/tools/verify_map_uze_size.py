#!/usr/bin/env python3
"""Validate one embedded MegaBomber map UZE against the fixed 60K record budget."""
from pathlib import Path
import struct, sys

HEADER=512
MAX_PROG=61440
MAX_RECORD=HEADER+MAX_PROG

if len(sys.argv)!=2:
    raise SystemExit(f'usage: {Path(sys.argv[0]).name} MAP.UZE')
p=Path(sys.argv[1])
b=p.read_bytes()
if len(b)<HEADER or b[:6]!=b'UZEBOX':
    raise SystemExit(f'{p}: invalid UZE')
prog=struct.unpack_from('<I',b,8)[0]
dep=struct.unpack_from('<I',b,0x195)[0]
if dep:
    raise SystemExit(f'{p}: embedded map unexpectedly has {dep} dependency bytes')
if prog>MAX_PROG:
    raise SystemExit(f'ERROR: {p}: program {prog} bytes exceeds 60K map budget by {prog-MAX_PROG} bytes')
if len(b)>MAX_RECORD:
    raise SystemExit(f'ERROR: {p}: file {len(b)} bytes exceeds {MAX_RECORD}-byte fixed map record')
print(f'{p}: program {prog}/{MAX_PROG} bytes, {MAX_PROG-prog} bytes free')
