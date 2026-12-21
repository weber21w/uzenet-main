#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
missing=[]
for m in range(29):
    p=r/'data'/'graphics'/f'map{m}'/'leveltiles.png'
    if not p.exists(): missing.append(m)
if missing:
    raise SystemExit('FAIL: map directories without canonical leveltiles.png: '+','.join(map(str,missing)))
print('PASS: every MAP0..28 graphics directory contains leveltiles.png')
