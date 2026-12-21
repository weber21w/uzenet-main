"""Summarize frame-budget captures; keep interrupt time explicit."""
import collections, json, math, subprocess, sys
from pathlib import Path
root=Path(sys.argv[1])
hz=28636360
rows=[]; all_frames=[]; worst=None
for path in sorted(root.glob('seed-*/result.json')):
    r=json.loads(path.read_text()); all_frames.extend(r['frames'])
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output(
        ['avr-nm',str(path.parent/'CatacombsOfTheDamned.elf')],text=True).splitlines()
        if len(p:=line.split())==3}
    for profile in r['profiles']:
        name=profile['scene']; frames=[f for f in r['frames'] if f['scene']==name]
        times=sorted(f['total_cycles']/hz*1000 for f in frames)
        raw=json.loads((path.parent/f'{name}-instructions.json').read_text())
        core=sum(s['cycles'] for s in raw['samples'] if symbols['sub_video_mode_23']<=s['pc']*2<symbols['Display'])
        functions=dict(profile['functions'])
        presentation=sum(c for n,c in functions.items() if n.startswith('vm23_display') or n in ('Display','ArduboyDisplay'))
        divisions=sum(c for n,c in functions.items() if 'divmod' in n)
        stage_means={key:sum(f[key] for f in frames)/len(frames)/hz*1000 for key in frames[0] if key.endswith('_cycles')}
        row=dict(seed=r['seed'],scene=name,frames=len(frames),fps=len(frames)*hz/sum(f['total_cycles'] for f in frames),
                 median_ms=times[len(times)//2],p95_ms=times[math.ceil(len(times)*.95)-1],worst_ms=max(times),
                 over_33_333_ms=sum(t>1000/30 for t in times),over_34_ms=sum(t>34 for t in times),
                 stage_elapsed_mean_ms=stage_means,
                 exclusive_core_isr_ms=core/len(frames)/hz*1000,
                 exclusive_sprite_outline_ms=(functions.get('DrawScaledOutline',0)+functions.get('SpriteOutline_Expand',0))/len(frames)/hz*1000,
                 exclusive_division_ms=divisions/len(frames)/hz*1000,
                 exclusive_presentation_ms=presentation/len(frames)/hz*1000)
        rows.append(row)
        f=max(frames,key=lambda f:f['total_cycles'])
        if worst is None or f['total_cycles']>worst['total_cycles']: worst=dict(f,seed=r['seed'])
summary=dict(rom_sha256=r['rom_sha256'],sampled_frames=len(all_frames),rows=rows,worst=worst)
(root/'summary.json').write_text(json.dumps(summary,indent=2))
for r in rows:
    print(f"{r['seed']:04x} {r['scene']:13} {r['fps']:6.2f} FPS  p95 {r['p95_ms']:6.2f} ms  max {r['worst_ms']:6.2f} ms  >34ms {r['over_34_ms']}/{r['frames']}")
print('WORST',json.dumps(worst))
