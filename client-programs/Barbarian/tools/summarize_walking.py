"""Compare display motion against the published unsmoothed ROM."""
from pathlib import Path
import hashlib,json,sys
R=Path(__file__).resolve().parents[1]
a=json.loads((R/'build/motion-baseline/results.json').read_text())
b=json.loads((R/(sys.argv[1] if len(sys.argv)>1 else 'build/motion-smooth/results.json')).read_text())
assert a['passed'] and b['passed']
assert b['rom_sha256']==hashlib.sha256((R/'default/BARBARIA.uze').read_bytes()).hexdigest()
assert a['rom_sha256']=='96df2efbd1397dbaff644f7462c7aee2b0c8281845cf0ca66b23b66f5a7fe463'
ma=a['walking_motion'];mb=b['walking_motion']
assert ma['video_fields']==mb['video_fields']==120
assert mb['changed_positions']>=24 and mb['maximum_pixel_jump']<=3
assert mb['changed_positions']>ma['changed_positions'] # Full-view camera pans have a different draw cost.
# The debugger resumes at a different input-sampling phase after composing the
# fixture. A faster renderer can miss the initial idle sample entirely. Align
# the first complete cell transition visible in both captures, then require
# exact cells and states at equal elapsed ticks after that measured boundary.
# This is a fixed measured offset, never a search for a best-fitting shift.
first_a,first_b=ma['samples'][0],mb['samples'][0]
boundary=max(first_a['cell'],first_b['cell'])+1
def anchor(samples):
 return next(v for u,v in zip(samples,samples[1:]) if u['cell']==boundary-1 and v['cell']==boundary)
first_a,first_b=anchor(ma['samples']),anchor(mb['samples'])
assert first_a['state']==first_b['state']
cells_a={s['frame']-first_a['frame']:(s['cell'],s['state']) for s in ma['samples'] if s['frame']>=first_a['frame']}
cells_b={s['frame']-first_b['frame']:(s['cell'],s['state']) for s in mb['samples'] if s['frame']>=first_b['frame']}
shared=sorted(cells_a.keys() & cells_b.keys())
assert len(shared)>=30
assert all(cells_a[f]==cells_b[f] for f in shared)
def summary(m):
 s=m['samples']
 return dict(position_changes=m['changed_positions'],position_changes_per_second=m['changed_positions']/2,
  maximum_pixel_jump=m['maximum_pixel_jump'],first_cell=s[0]['cell'],last_cell=s[-1]['cell'],
  game_ticks_between_samples=(s[-1]['frame']-s[0]['frame'])&65535)
r=dict(passed=True,rom_sha256=b['rom_sha256'],baseline_sha256=a['rom_sha256'],video_fields=120,
 baseline=summary(ma),smoothed=summary(mb),
 alignment='first complete common cell transition',alignment_cell=boundary,matched_canonical_states=True,
 matched_canonical_frames=len(shared),capture_origin_tick_offset=first_b['frame']-first_a['frame'],hardware_tested=False)
(R/'build/walking-comparison.json').write_text(json.dumps(r,indent=2)+'\n')
print(json.dumps(r))
