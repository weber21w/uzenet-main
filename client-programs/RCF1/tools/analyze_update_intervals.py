"""Measure actual update writes, separately from per-field counter samples.

Use RCP_UPDATE_TRACE=1 with the filtered emulator from stage_frame_profiler.py.
The emulator observes writes without adding AVR instructions or SRAM.
"""
from pathlib import Path
import json,statistics,sys
report=[]
for name in sys.argv[1:]:
    p=Path(name);events=json.loads(p.read_text());pairs=list(zip(events,events[1:]))
    assert pairs and all((b['value']-a['value'])&255==1 for a,b in pairs),'trace lost or duplicated updates'
    samples=[dict(cycles=(b['abs_cycle']-a['abs_cycle'])&0xffffffff,
        foreground_cycles=(b['fg_cycle']-a['fg_cycle'])&0xffffffff,
        from_row=a['row'],to_row=b['row'],from_value=a['value']) for a,b in pairs]
    ordered=sorted(s['cycles'] for s in samples)
    report.append(dict(source=p.name,updates=len(events),mean_cycles=statistics.mean(ordered),
        p99_cycles=ordered[min(len(ordered)-1,int(len(ordered)*.99))],max_cycles=max(ordered),
        max_ms=1000*max(ordered)/28636360,intervals_over_1_5_fields=sum(v>476840*1.5 for v in ordered),
        intervals_over_2_fields=sum(v>476840*2 for v in ordered),
        longest=sorted(samples,key=lambda s:-s['cycles'])[:10]))
assert report
Path(sys.argv[1]).with_name('update-intervals.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
