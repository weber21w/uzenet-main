#!/usr/bin/env python3
"""Compare actual game/compositor snapshots from two test_spi_backend runs."""
import argparse,hashlib,json
from pathlib import Path

def compare(before,after,output):
 a=sorted(before.glob('snapshot-*.bin'));b=sorted(after.glob('snapshot-*.bin'))
 assert a and [p.name for p in a]==[p.name for p in b], 'Snapshot sets differ'
 digest=hashlib.sha256()
 for old,new in zip(a,b):
  x,y=old.read_bytes(),new.read_bytes()
  assert x==y, f'Gameplay/compositor trace differs: {old.name}'
  digest.update(x)
 report=dict(passed=True,snapshots=len(a),identical_bytes=sum(p.stat().st_size for p in a),trace_sha256=digest.hexdigest(),scope='same controller fixtures and assets; scene, sprite descriptors, tile IDs, palettes and packed pixels identical')
 output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))

if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('before',type=Path);p.add_argument('after',type=Path);p.add_argument('output',type=Path)
 a=p.parse_args();compare(a.before,a.after,a.output)
