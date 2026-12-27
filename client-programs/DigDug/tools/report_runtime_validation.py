#!/usr/bin/env python3
"""Summarize captured live/dense Vsync timing and two stack watermark runs."""
from pathlib import Path
import hashlib
import json

root=Path(__file__).resolve().parents[1]
out=root/'default'
rom=out/'DIGDUG.uze'
def read(name):
    path=out/name
    assert path.stat().st_mtime>=rom.stat().st_mtime, f'{name} predates firmware'
    return json.loads(path.read_text(encoding='utf-8-sig'))

summary={'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'workloads':[]}
for layout,frame,minimum in (('aligned50',1200,32),('gameplay',1200,120),('gameplay',1600,120)):
    samples=read(f'pipeline-{layout}-frame{frame}-sweep.json')
    if isinstance(samples,dict): samples=[samples]
    assert len(samples)>=minimum
    assert all(s['complete']['row_pulse']<26 for s in samples)
    assert all(s['through_music_and_callback_cycles']>=s['cycles'] for s in samples)
    if layout=='aligned50':
        assert all(s['allocated_tiles']==50 and s['music_playing'] for s in samples)
    summary['workloads'].append({
        'layout':layout,'starting_frame':frame,'fields':len(samples),
        'music_playing_fields':sum(s['music_playing'] for s in samples),
        'max_allocated_tiles':max(s['allocated_tiles'] for s in samples),
        'max_compositor_cycles':max(s['cycles'] for s in samples),
        'max_through_music_callback_cycles':max(s['through_music_and_callback_cycles'] for s in samples),
        'latest_return_row':max(s['complete']['row_pulse'] for s in samples)})
watermarks=[read(f'stack-watermark-seed{seed}.json') for seed in (165,90)]
assert {s['seed'] for s in watermarks}=={165,90}
assert all(s['final_frame']==7840 and s['untouched_gap_bytes']>0 for s in watermarks)
assert watermarks[0]['lowest_changed_address']==watermarks[1]['lowest_changed_address']
summary['stack']={'patterns':len(watermarks),
    'observed_stack_bytes':max(s['observed_stack_bytes'] for s in watermarks),
    'untouched_gap_bytes':min(s['untouched_gap_bytes'] for s in watermarks),
    'limitation':'Observed watermark depth for tested paths; not a universal worst-case bound.'}
(out/'runtime-validation.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))
