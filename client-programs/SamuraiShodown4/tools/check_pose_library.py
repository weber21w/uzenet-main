"""Validate captured-pose coverage, on-chip directory entries and flipped pairs."""
import json,struct
from pathlib import Path
import numpy as np
from walk_reference import unpack

ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/walk'
meta=json.loads((OUT/'assets.json').read_text());pack=(OUT/'WALK.DAT').read_bytes()
records=meta['pose_library'];directory=meta['pose_directory_offset'];counts=[]
for fighter,name in enumerate(('ryu','ken')):
    source=json.loads((ROOT/f'build/extracted/{name}/poses.json').read_text())
    stored={r['pose'] for r in records if r['fighter']==fighter}
    assert stored=={p['id'] for p in source},('Missing captured pose',name)
    counts.append(len(stored))
for i,r in enumerate(records):
    actual=struct.unpack_from('<IHHBBBB',pack,directory+i*12)
    assert actual==(r['offset'],r['bytes'],r['pose'],r['width'],r['height'],r['fighter'],r['flipped'])
    assert r['bytes']==r['width']//2*r['height']
    assert r['offset']>=65904 and r['offset']+r['bytes']<=directory
    if i%2:
        prev=records[i-1]
        a=unpack(pack[prev['offset']:prev['offset']+prev['bytes']],prev['width'])
        b=unpack(pack[r['offset']:r['offset']+r['bytes']],r['width'])
        assert np.array_equal(a[:,::-1],b),('Incorrect flipped pose',r)
report=dict(passed=True,ryu_poses=counts[0],ken_poses=counts[1],stored_library_images=len(records),
            directory_bytes=len(records)*12,flipped_pairs_verified=len(records)//2)
(OUT/'pose-library-checks.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
