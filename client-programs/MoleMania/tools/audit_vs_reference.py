"""Controller-driven linked-ROM movement, boots and animation observations."""
import json
from pathlib import Path
from tgb_reference import LinkedReference

OUT=Path('build/vs-fidelity');OUT.mkdir(parents=True,exist_ok=True)
def part(raw,seat):return raw[seat*len(raw)//2:(seat+1)*len(raw)//2]
def actor(raw,seat):
    o=part(raw,seat)[57560:57720]
    pieces=[list(o[i:i+4]) for i in range(0,72,4) if 0<o[i]<160 and 0<o[i+1]<168 and
        ((seat==1 and (o[i+3]&7)==4) or (seat==0 and 0x60<=o[i+2]<0x98 and (o[i+3]&7)==0))]
    return dict(x=min(p[1] for p in pieces)-8,y=min(p[0] for p in pieces)-16,tiles=[p[2:] for p in pieces]) if pieces else None
report={}
with LinkedReference() as gb:
    for seat in (0,1):
        for surface in ((False,True) if seat==0 else (True,)):
            for name,key in [('up',16),('down',32),('left',64),('right',128)]:
                gb.restore('build/vs-reference/stage01.state')
                if seat==0 and surface:
                    for key0 in (16,128,128):gb.run(8,key0);gb.run(40)
                    gb.run(3,256);gb.run(100)
                if seat==1:
                    for key1 in (16,64,64):gb.run(8,0,key1);gb.run(40)
                initial=gb.state();trace=[]
                for f in range(64):
                    gb.run(1,key if seat==0 else 0,key if seat==1 else 0)
                    raw=gb.state();trace.append(actor(raw,seat))
                    if f in (0,3,7,11,15,23,31,47,63):
                        (OUT/f'actor{seat}-{int(surface)}-{name}-{f+1:02d}.state').write_bytes(raw)
                report[f'move-{seat}-{int(surface)}-{name}']=trace
                if seat==1:
                    gb.restore(initial);gb.run(8,0,key);gb.run(40);facing=gb.state()
                    for action,button in [('swing',256),('throw',1)]:
                        gb.restore(facing);trace=[]
                        for f in range(100):
                            gb.run(1,0,button if f<8 else 0);raw=gb.state();trace.append(actor(raw,1))
                            if f in (0,3,7,11,15,23,31,39,43,47,51,63,95):
                                (OUT/f'farmer-{name}-{action}-{f+1:02d}.state').write_bytes(raw)
                        report[f'{name}-{action}']=trace
    # The stage-seven underground boot lies along Muddy's starting row.
    gb.restore('build/vs-reference/stage07.state');trace=[]
    key=128
    for f in range(1000):
        before=actor(gb.state(),0)
        if before['x']>=128:key=64
        elif before['x']<=16:key=128
        gb.run(1,key);trace.append(actor(gb.state(),0))
        if f in (63,127,255,511,767):gb.image(OUT/f'boots-{f+1}.png')
    report['boots']=trace
    gb.restore('build/vs-reference/stage01.state');events=[];old=None
    for f in range(3000):
        gb.run(1);raw=gb.state();o=part(raw,1)[57560:57720]
        pieces=[list(o[i:i+4]) for i in range(24,40,4) if 0<o[i]<160 and 0<o[i+1]<168]
        if pieces!=old:events.append(dict(frame=f,pieces=pieces));old=pieces
        if pieces and len(events)<4:(OUT/f'maggie-{f}.state').write_bytes(raw)
    report['maggie']=events
(OUT/'observations.json').write_text(json.dumps(report))
for key,trace in report.items():
    if key=='maggie':print(key,trace[:8], 'changes',len(trace));continue
    origins=sorted({(s['x'],s['y']) for s in trace if s})
    poses={str(s['tiles']) for s in trace if s}
    print(key,origins[:4],origins[-4:],'poses',len(poses))
