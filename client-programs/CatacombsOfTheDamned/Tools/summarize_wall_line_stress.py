"""Validate paired framebuffer captures and summarize wall-line stress runs."""
import json, sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]/'default'
out=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else root/'frame-budget-lines'
baseline=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None
hz=28636360
pairs=[(f'seed-{s}',(baseline or root/'frame-budget-wall')/f'seed-{s}',out/f'seed-{s}') for s in ('1234','beef','c07d')]
pairs += [(f'floor-{f}',baseline/f'stress-after-{f}' if baseline else out/f'stress-before-{f}',out/f'stress-after-{f}') for f in (5,10)]
results=[]; total=0
for label,before,after in pairs:
    a=json.loads((before/'result.json').read_text()); b=json.loads((after/'result.json').read_text())
    assert a['map_sha256']==b['map_sha256']
    assert len(a['frames'])==len(b['frames'])
    for x,y in zip(a['frames'],b['frames']):
        for key in ('scene','index','fixture','active_enemies','framebuffer_sha256'):
            assert x[key]==y[key],(label,x['scene'],x['index'],key)
    total+=len(b['frames'])
    for scene in dict.fromkeys(f['scene'] for f in b['frames']):
        row=dict(capture=label,scene=scene,stack_gap=b['stack_gap'])
        for name,data in (('before',a),('after',b)):
            frames=[f for f in data['frames'] if f['scene']==scene]
            work=[sum(f[k] for k in ('input_cycles','simulation_cycles','render_cycles','presentation_cycles')) for f in frames]
            row[name]=dict(fps=len(frames)*hz/sum(f['total_cycles'] for f in frames),
                worst_ms=max(f['total_cycles'] for f in frames)*1000/hz,
                over_34_ms=sum(f['total_cycles']>hz*.034 for f in frames),
                minimum_nominal_headroom_ms=1000/30-max(work)*1000/hz)
        if 'queued_drawables' in frames[0]:row['maximum_queued_drawables']=max(f['queued_drawables'] for f in frames)
        results.append(row)
        print(label,scene,json.dumps(row['after']))
report=dict(compared_frames=total,all_framebuffers_match=True,rows=results)
(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS:',total,'AVR framebuffers match')
