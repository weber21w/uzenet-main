#!/usr/bin/env python3
"""Compare retained primary evidence before and after the native timer optimization."""
from hashlib import sha256
import json
from pathlib import Path
from rom import ROOT,write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main():
    before=ROOT/'data/tests/apu-wave-before-optimization';after=ROOT/'data/tests/apu-wave'
    snapshot=json.loads((before/'snapshot.json').read_text());assert snapshot['passed']
    assert all(h(before/p)==v for p,v in snapshot['files'].items())
    old=json.loads((before/'report.json').read_text());new=json.loads((after/'report.json').read_text())
    oldbench=json.loads((before/'benchmark.json').read_text());newbench=json.loads((after/'benchmark.json').read_text())
    assert old['passed'] and new['passed'] and oldbench['passed'] and newbench['passed']
    assert all(h(ROOT/p)==v for p,v in new['sources'].items())
    assert all(h(ROOT/p)==v for p,v in newbench['sources'].items())
    assert h(before/'apu_wave.S')==old['sources']['src/apu_wave.S']==oldbench['sources']['src/apu_wave.S']
    assert h(before/'apu-wave.elf')==old['fixture_elf_sha256']==oldbench['sources']['data/tests/apu-wave/apu-wave.elf']
    assert h(after/'apu-wave.elf')==new['fixture_elf_sha256']
    for key in ('cases','snapshot_replay_batches','input_stream_sha256','primary_endpoint_sha256'):
        assert old[key]==new[key],('Changed comparison corpus or endpoint',key)
    oldrows={r['name']:r for r in oldbench['results']};newrows={r['name']:r for r in newbench['results']}
    assert oldrows.keys()==newrows.keys()
    rows=[]
    for name,previous in oldrows.items():
        current=newrows[name];assert previous['input']==current['input'] and previous['native_entry']==current['native_entry']
        rows.append(dict(name=name,before_cycles=previous['function_cycles'],after_cycles=current['function_cycles'],
            cycles_saved=previous['function_cycles']-current['function_cycles']))
    files=(before/'snapshot.json',after/'report.json',after/'benchmark.json',Path(__file__))
    report=dict(passed=True,scope=__doc__,cases=new['cases'],replay_batches=new['snapshot_replay_batches'],
        primary_endpoints_unchanged=True,sources={str(p.relative_to(ROOT)):h(p) for p in files},
        before_source_sha256=h(before/'apu_wave.S'),after_source_sha256=h(ROOT/'src/apu_wave.S'),
        results=rows,production_deadline_qualified=False,
        note='Selected CLI observations; no claim that every path improves or fits an active raster.')
    write_if_changed(after/'optimization.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: identical {new["cases"]} primary endpoints and {len(rows)} selected timer comparisons')


if __name__=='__main__':main()
