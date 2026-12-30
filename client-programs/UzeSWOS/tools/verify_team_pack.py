#!/usr/bin/env python3
from pathlib import Path
import sys
p=Path(sys.argv[1]);d=p.read_bytes()
if len(d)<8 or d[:4]!=b'USW1': raise SystemExit('ERROR: bad UzeSWOS team-pack header')
count=int.from_bytes(d[4:6],'little');entry=d[6]
if entry!=18 or count<2 or count>3413: raise SystemExit('ERROR: invalid team directory')
if (d[7]&7)!=7: raise SystemExit('ERROR: pack must contain tactics, pitch, and packed sprite banks')
need=8+count*entry+count*684+4200+41580+2668+1682
if len(d)!=need: raise SystemExit(f'ERROR: pack size {len(d)} != expected {need}')
for i in range(count):
    ent=d[8+i*18:8+(i+1)*18]
    if ent[17]>=12: raise SystemExit(f'ERROR: unsupported tactic in directory entry {i}')
print(f'OK: {count} teams, {count*entry} bytes selector index, 4200-byte tactic bank, 41580-byte pitch background, 4350-byte fixed-record sprite bank, {len(d)} bytes')
