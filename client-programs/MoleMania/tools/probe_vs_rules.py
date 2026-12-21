"""Observe original boots and Maggie without modifying game state."""
import json
from pathlib import Path
from tgb_reference import LinkedReference
def part(raw,seat):return raw[seat*len(raw)//2:(seat+1)*len(raw)//2]

out=Path('build/vs-rules-reference');out.mkdir(exist_ok=True)
def board(raw,layer=0):
    b=part(raw,1);v=b[41048:57432];off=0x1800 if not layer else 0x1c00
    return [v[off+(3+y*2)*32+7+x*2] for y in range(7) for x in range(9)]
with LinkedReference() as gb:
    gb.restore('build/vs-reference/stage07.state');rows=[];last=None
    for f in range(1000):
        gb.run(1,128 if f<120 else 0);s=gb.state();b=part(s,0)
        row=board(s,1)
        if row!=last:
            rows.append(dict(frame=f,changes=[(i,a) for i,a in enumerate(row) if last is None or a!=last[i]]));last=row
        if f in (0,60,100,120,121,122,180,240,300,360,420,480,600,800,999):
            (out/f'boots-{f}.state').write_bytes(s)
    (out/'boots-board.json').write_text(json.dumps(rows))
    gb.restore('build/vs-reference/stage01.state');trace=[];last=None
    for f in range(2200):
        gb.run(1);s=gb.state();b=part(s,1);o=b[57560:57720];row=board(s)
        body=[list(o[i:i+4]) for i in range(0,72,4) if (o[i+3]&7)==5 and 0<o[i]<160 and 0<o[i+1]<168]
        actor=list(b[8280+0x240:8280+0x260])
        changes=[(i,a) for i,a in enumerate(row) if last is not None and a!=last[i]];last=row
        trace.append(dict(frame=f,body=body,entity=actor,changes=changes))
        if f in (850,900,950,1000,1050,1100,1150,1200):
            (out/f'maggie-{f}.state').write_bytes(s)
    (out/'maggie.json').write_text(json.dumps(trace))
    print('Maggie board changes',[(r['frame'],r['changes']) for r in trace if r['changes']])
    print('Maggie entities',[(r['frame'],r['entity']) for r in trace[800:1250:50]])
print('Boot board',rows)
