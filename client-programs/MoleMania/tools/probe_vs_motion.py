"""Read original linked actor movement and boot timer after controller setup."""
import json
from pathlib import Path
from tgb_reference import LinkedReference
out=Path('build/vs-rules-reference')
def ram(raw,seat=0):return raw[seat*len(raw)//2+8280:seat*len(raw)//2+8280+8192]
report={}
with LinkedReference() as gb:
    for name,stage,setup,p0,p1 in [
        ('tunnel_walk',1,[],128,0),('soil_walk_and_boot',7,[],128,0),
        ('surface_walk',1,[(8,256,0),(60,0,0)],128,0),
        ('farmer_walk',1,[],0,16),
        ('pull',1,[(8,128,0),(40,0,0),(8,16,0),(40,0,0),(8,256,0),(60,0,0),(8,1,0)],33,0)]:
        gb.restore(f'build/vs-reference/stage{stage:02d}.state')
        for n,a,b in setup:gb.run(n,a,b)
        trace=[]
        for f in range(720 if 'boot' in name else 80):
            gb.run(1,p0 if f<160 else 0,p1);r=ram(gb.state())
            trace.append(dict(frame=f,muddy=list(r[0x1144:0x1177]),farmer=list(r[0x1100:0x1140])))
        report[name]=trace
        gb.image(out/(name+'.png'))
(out/'motion.json').write_text(json.dumps(report))
for name,trace in report.items():
    if 'boot' in name:
        print(name,'timer transitions',[(r['frame'],r['muddy'][49]|r['muddy'][50]<<8) for i,r in enumerate(trace) if i==0 or (r['muddy'][49]|r['muddy'][50]<<8)>(trace[i-1]['muddy'][49]|trace[i-1]['muddy'][50]<<8)])
    print(name,[(r['frame'],r['muddy'][3],r['muddy'][7:11],r['muddy'][16:18]) for r in trace[:24:3]])
