#!/usr/bin/env python3
"""Recover all four original TAS river crossings and CROSS.LIB RNG strokes."""
import csv
import hashlib
import json
from pathlib import Path
import zipfile
from analyze_reference_tas import apple_float,variables,state
ROOT=Path(__file__).resolve().parents[1]


def main():
    capture=ROOT/'tests/build/tas-replay'
    for folder,filename in [('rng','rng.tsv'),('daily','snapshots.zip'),('full','snapshots.zip')]:
        manifest=json.loads((capture/folder/'replay_manifest.json').read_text())
        assert hashlib.sha256((capture/folder/filename).read_bytes()).hexdigest()==manifest['capture_files'][filename]
    with (capture/'rng/rng.tsv').open() as f:calls=list(csv.DictReader(f,delimiter='\t'))
    days=json.loads((ROOT/'tests/fixtures/daily_original.json').read_text())['vectors']
    vectors=[]
    with zipfile.ZipFile(capture/'daily/snapshots.zip') as daily:
        for index,call in enumerate(calls):
            if call['line']!='50085':continue
            v=next(v for v in days if v['random_after_weather'].upper()==call['seed_before'])
            raw=daily.read(f"daily/{v['day']:04d}_3200.bin");s=variables(raw)['scalars']
            steps=[];cursor=index+1
            for step in range(114):
                a,b=calls[cursor:cursor+2];cursor+=2
                expected_line='50070' if step<53 else '50080'
                assert a['line']==b['line']==expected_line
                x=int((57 if step<53 else 49)*apple_float(bytes.fromhex(a['seed_after'])))
                y=int(((57-x) if step<53 else x)*apple_float(bytes.fromhex(b['seed_after'])))
                if step<53:stroke=[114+2*step,136,218,77+step,6,58+2*x,27+y]
                else:
                    n=step-53;stroke=[58,24+n,58+2*n,24,4,114+2*x,136-y]
                steps.append({'stroke':stroke,'seed_after':b['seed_after'].lower()})
            assert calls[cursor]['line'] not in ('50070','50080','50060')
            vectors.append({'frame':int(call['frame']),'landmark':int(s['LM']),
                'before':v['before'],'after':v['after'],'random_before':v['random_before'],
                'guide':int(s['IX']),'geometry':{k:s[k] for k in ('RD','RW','RS')},
                'animation_seed':call['seed_after'].lower(),'after_animation_seed':steps[-1]['seed_after'],
                'steps':steps})
    assert [v['landmark'] for v in vectors]==[1,2,9,12]
    # Stable ordinary snapshots after the two early crossings and at the next river.
    checkpoints={}
    with zipfile.ZipFile(capture/'full/snapshots.zip') as z:
        for name,frame in [('kansas_crossed',6600),('big_blue_arrival',7200),('big_blue_crossed',8510)]:
            raw=z.read(f'ram/{frame:05d}.bin');captured=state(variables(raw))
            assert captured and all(isinstance(n,str) and n.isascii() for n in captured['names']),name
            checkpoints[name]={'frame':frame,'state':captured}
    result={'source':'Unmodified original Virtu TAS replay; RIVER.LIB/CROSS.LIB',
        'rng_tsv_sha256':hashlib.sha256((capture/'rng/rng.tsv').read_bytes()).hexdigest(),
        'daily_snapshots_sha256':hashlib.sha256((capture/'daily/snapshots.zip').read_bytes()).hexdigest(),
        'scope':'Four successful float crossings, including the Shoshoni guide; all 912 animation RNG transitions',
        'vectors':vectors,'checkpoints':checkpoints}
    (ROOT/'tests/fixtures/river_original.json').write_text(json.dumps(result,indent=2)+'\n')
    print('Original rivers: four float resolutions, 456 bank strokes / 912 animation draws')
if __name__=='__main__':main()
