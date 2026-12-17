#!/usr/bin/env python3
"""Extract 99 original routine-3200/3207/3260 observations as daily test vectors."""
import gzip
import hashlib
import json
from pathlib import Path
import zipfile
from analyze_reference_tas import ROOT,variables

def main():
    root=ROOT/'tests/build/tas-replay';capture=root/'daily'
    manifest=json.loads((capture/'replay_manifest.json').read_text())
    for name,digest in manifest['capture_files'].items():
        assert hashlib.sha256((capture/name).read_bytes()).hexdigest()==digest,name
    raw=gzip.decompress((capture/'lowram.bin.gz').read_bytes())
    assert raw==gzip.decompress((root/'full/lowram.bin.gz').read_bytes()),'observation altered original replay'
    assert (capture/'frames.tsv').read_bytes()==(root/'full/frames.tsv').read_bytes()
    vectors=[]
    with zipfile.ZipFile(capture/'snapshots.zip') as z,zipfile.ZipFile(root/'full/snapshots.zip') as original:
        assert all(z.read(n)==original.read(n) for n in original.namelist()),'observation altered a RAM/video snapshot'
        common_snapshots=len(original.namelist())
        days=sorted({n.split('/')[1].split('_')[0] for n in z.namelist() if n.startswith('daily/')})
        def select(data):
            s=data['scalars'];a=data['arrays']
            return {'scalars':{k:s.get(k,0) for k in ('NP','R','P','LM','NM','AY','AM','AD','PF','H','AR','AS','FS','HR','MD','M','D','W','TM','PP','SD','FC','OP','F0','BS','TR','TS','QT','QP','H0')},
                    'arrays':{k:a[k]['values'] for k in ('I','H1','H2','N$')}}
        for day in days:
            vectors.append({'day':int(day),'random_before':z.read(f'daily/{day}_3200.bin')[201:206].hex(),
                'random_after_weather':z.read(f'daily/{day}_3207.bin')[201:206].hex(),'before':select(variables(z.read(f'daily/{day}_3200.bin'))),
                'weather':select(variables(z.read(f'daily/{day}_3207.bin'))),
                'after':select(variables(z.read(f'daily/{day}_3260.bin')))})
    assert len(vectors)==99
    output=ROOT/'tests/fixtures';output.mkdir(exist_ok=True)
    (output/'daily_original.json').write_text(json.dumps({'provenance':json.loads((capture/'replay_manifest.json').read_text()),
        'observation_matches_uninstrumented_snapshot_count':common_snapshots,
        'observation_matches_uninstrumented_lowram_sha256':hashlib.sha256(raw).hexdigest(),
        'scope':'Deterministic daily update after weather resolution; excludes RNG/event selection',
        'vectors':vectors},indent=2)+'\n')
    print('Original daily vectors: 99 days; instrumentation preserves all original frame/low-RAM data')
if __name__=='__main__':main()
