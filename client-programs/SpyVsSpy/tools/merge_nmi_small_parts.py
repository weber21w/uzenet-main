#!/usr/bin/env python3
"""Join complete, guarded native NMI batches without weakening comparisons.

Each batch executes both native entries against original execution. Only the
last batch checks device APIs after regenerating the entire reference prefix.
This combines independent call checks, not a contiguous native gameplay run.
"""
from hashlib import sha256
import json
from pathlib import Path
from rom import ROOT, write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main():
    directory=ROOT/'data/tests/nmi-banked-small';paths=sorted((directory/'parts').glob('*.json'))
    assert paths,'No guarded NMI parts'
    parts=[json.loads(p.read_text()) for p in paths];position=0;state=sha256();bus=sha256();results=[]
    baseline=json.loads((ROOT/'data/tests/nmi-banked-late/report.json').read_text())
    shared=('rom_sha256','emulator_sha256','sources','fixture_elf_sha256','reference_executable_sha256','native_entries_verified',
        'device_context_bytes','dma_scratch_bytes','live_source_hot_bytes','oam_bytes','cpu_stack_excluded','dma_timing_reference')
    for p,r in zip(paths,parts):
        assert r['passed'] and r['range_start']==position and r['range_end']>position,(p,position)
        assert r['memory_guards_checked'] and r['source_hashes_checked'] and r['independent_native_batch']
        assert r['calls']==r['range_end']-r['range_start']==len(r['results']) and r['native_calls']==2*r['calls']
        assert all(r[k]==parts[0][k] for k in shared),(p,'Different build/reference')
        for source,digest in r['sources'].items():assert h(ROOT/source)==digest,(p,source)
        for key,label,digest_key in (('state_feed_file','state','state_feed_sha256'),('bus_feed_file','bus','bus_feed_sha256')):
            raw=(ROOT/r[key]).read_bytes();assert sha256(raw).hexdigest()==r[digest_key]
            if label=='state':
                assert len(raw)==6496*r['calls'] and r[digest_key]==r['state_and_output_sha256'];state.update(raw)
            else:
                assert len(raw)==8*r['device_events'] and r[digest_key]==r['bus_timestamp_feed_sha256'];bus.update(raw)
        assert r['reference_exhausted']==(r is parts[-1])
        assert (r['device_apis'] is not None)==(r is parts[-1])
        position=r['range_end'];results.extend(r['results'])
    assert position==baseline['calls']==3914 and results==baseline['results']
    assert h(directory/'nmi-banked-small.elf')==parts[0]['fixture_elf_sha256']
    final=dict(parts[-1])
    for key in ('range_start','range_end','reference_exhausted','state_feed_file','state_feed_sha256',
            'bus_feed_file','bus_feed_sha256','memory_guards_checked','source_hashes_checked','independent_native_batch'):
        final.pop(key)
    final.update(calls=position,native_calls=2*position,snapshot_replays=position,results=results,
        device_events=sum(p['device_events'] for p in parts),captured_inputs=sum(p['captured_inputs'] for p in parts),
        computed_status_values=sorted({v for p in parts for v in p['computed_status_values']}),
        dma_stall_clocks=sorted({v for p in parts for v in p['dma_stall_clocks']}),
        interrupt_sreg_values_tested=sorted({v for p in parts for v in p['interrupt_sreg_values_tested']}),
        state_and_output_sha256=state.hexdigest(),bus_timestamp_feed_sha256=bus.hexdigest(),
        native_body_cycles_min=min(p['native_body_cycles_min'] for p in parts),
        native_body_cycles_max=max(p['native_body_cycles_max'] for p in parts),
        guarded_independent_batches=True,contiguous_native_gameplay_run=False,
        batch_reports={str(p.relative_to(ROOT)):h(p) for p in paths},merge_tool_sha256=h(__file__))
    for key in ('calls','native_calls','device_events','state_and_output_sha256','bus_timestamp_feed_sha256','primary_command_stream_sha256'):
        assert final[key]==baseline[key],key
    assert final['device_apis']['cases']==380 and final['interrupt_sreg_values_tested']==list(range(256))
    write_if_changed(directory/'report.json',json.dumps(final,indent=2)+'\n')
    print(f'PASS: {len(parts)} guarded batches, 3914 original scenarios, 7828 native calls, 380 device API cases',flush=True)


if __name__=='__main__':main()
