#!/usr/bin/env python3
"""Join guarded game-loop ranges and independent native renderer frames."""
from hashlib import sha256
import json
import base64
from pathlib import Path
from rom import ROOT,write_if_changed
from mainloop_small_vectors import encoded

def h(p):return sha256(Path(p).read_bytes()).hexdigest()

def validate(parts):
    for r in parts:
        assert r['passed'] and r['guarded_independent_batch']
        for p,digest in r['sources'].items():assert h(ROOT/p)==digest,p
        for p,digest in r.get('bindings',{}).items():assert h(ROOT/p)==digest,p
        for key in ('sources','fixture_elf_sha256'):
            assert r[key]==parts[0][key],key

def mainloop():
    d=ROOT/'data/tests/mainloop-small';paths=sorted((d/'parts').glob('*.json'))
    assert paths;parts=[json.loads(p.read_text()) for p in paths];validate(parts)
    baseline=json.loads((ROOT/'data/tests/mainloop-late/report.json').read_text())
    cache=json.loads((d/'vectors.json').read_text())
    for p,digest in cache['bindings'].items():assert h(p)==digest,p
    assert h(d/'vectors-data.json')==cache['data_sha256']
    rows=[(label,kind,actor,arg,base64.b64decode(before,validate=True),base64.b64decode(video,validate=True),
        base64.b64decode(pads,validate=True),seed) for label,kind,actor,arg,before,video,pads,seed in json.loads((d/'vectors-data.json').read_text())]
    assert len(rows)==1075 and sha256(encoded(rows)).hexdigest()==cache['vectors_sha256']==baseline['vectors_sha256']
    position=0;results=[];abi=set()
    for r in parts:
        assert r['range_start']==position and r['range_end']>position
        end=r['range_end'];assert r['cases']==len(r['results'])==end-position
        assert r['vectors_sha256']==sha256(encoded(rows[position:end])).hexdigest()
        results.extend(r['results']);abi.update(r['call_saved_abi_kinds_checked']);position=end
    assert position==1075 and results==baseline['results']
    final=dict(parts[0]);final.pop('range_start');final.pop('range_end');final.pop('guarded_independent_batch')
    final.update(cases=position,results=results,vectors_sha256=sha256(encoded(rows)).hexdigest(),
        call_saved_abi_kinds_checked=sorted(abi),guarded_independent_batches=True,
        batch_reports={str(p.relative_to(ROOT)):h(p) for p in paths},merge_tool_sha256=h(__file__))
    assert final['vectors_sha256']==baseline['vectors_sha256']
    assert h(d/'mainloop-small.elf')==final['fixture_elf_sha256']
    write_if_changed(d/'report.json',json.dumps(final,indent=2)+'\n')
    print(f'PASS: {len(parts)} guarded ranges, all 1075 original game-loop cases',flush=True)

def renderer():
    d=ROOT/'data/tests/mux-warm-small';paths=sorted((d/'frame-parts').glob('*.json'))
    assert paths;parts=[json.loads(p.read_text()) for p in paths];validate(parts)
    baseline=json.loads((ROOT/'data/tests/mux-warm-late/report.json').read_text())
    assert len(parts)==baseline['source_cases'] and [p['frame_index'] for p in parts]==list(range(len(parts)))
    results=[]
    for r in parts:
        assert r['total_frames']==len(parts) and r['source_cases']==1 and r['cases']==len(r['results'])
        for key in ('fixture_uze_sha256','properties_sha256','bindings'):assert r[key]==parts[0][key]
        for row in r['results']:assert h(ROOT/row['plan_file'])==row['plan_sha256']
        results.extend(r['results'])
    assert len(results)==len(baseline['results'])==192
    for a,b in zip(results,baseline['results']):
        for key in ('name','step','plan_sha256','mode','rows'):assert a[key]==b[key],key
    final=dict(parts[0]);final.pop('frame_index');final.pop('guarded_independent_batch')
    final.update(source_cases=len(parts),cases=len(results),results=results,guarded_independent_batches=True,
        batch_reports={str(p.relative_to(ROOT)):h(p) for p in paths},merge_tool_sha256=h(__file__))
    assert h(d/'mux-warm-small.elf')==final['fixture_elf_sha256']
    assert h(d/'frozen/mux-warm-small.uze')==final['fixture_uze_sha256']
    write_if_changed(d/'report.json',json.dumps(final,indent=2)+'\n')
    print(f'PASS: {len(parts)} guarded frame cases, all 192 native renderer plans',flush=True)

if __name__=='__main__':
    import argparse,sys
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('family',choices=('mainloop','renderer'));p.add_argument('--py65-path')
    a=p.parse_args()
    if a.py65_path:sys.path.insert(0,str(Path(a.py65_path).resolve()))
    (mainloop if a.family=='mainloop' else renderer)()
