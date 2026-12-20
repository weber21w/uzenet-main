"""Audit emitted instructions, not generator arithmetic alone."""
from pathlib import Path
import re,json
text=Path('SPI_PROBE.lss').read_text();func={};current=None
for line in text.splitlines():
    m=re.match(r'^[0-9a-f]+ <([^>]+)>:',line)
    if m:current=m[1];func[current]=[];continue
    m=re.match(r'^\s*[0-9a-f]+:\s+(?:[0-9a-f]{2}\s+)+\s*([a-z]+)\s*(.*)',line)
    if m and current:func[current].append((m[1],m[2].split(';')[0].strip()))
cycles={'nop':1,'out':1,'in':1,'mov':1,'movw':1,'ldi':1,'clr':1,'eor':1,'st':2,'ld':2,'subi':1,'sbci':1,'brne':2,'sbi':2,'ret':4}
report=[]
for gap in range(12,25):
    for kind in ['pair','read','hold']:
        ops=func[f'{kind}_{gap}'];t=0;outs=[];reads=[];edge=None
        for op,arg in ops:
            if op=='out' and arg.startswith('0x2e,'):outs.append(t)
            if op=='in' and ', 0x2e' in arg:reads.append(t)
            if op=='sbi':edge=t+2
            t+=cycles[op]
        observed=outs[1]-outs[0] if kind=='pair' else reads[0]-outs[0] if kind=='read' else edge-outs[0]
        assert observed==gap,(kind,gap,observed,ops)
        report.append(dict(test=kind,gap=gap,observed_cycles=observed))
    # Taken stream loop: OUT + LD(2) + NOP + SUBI + SBCI + BRNE(2).
    ops=func[f'write_{gap}'];start=next(i for i,p in enumerate(ops) if p[0]=='out')
    loop=ops[start:next(i+1 for i,p in enumerate(ops) if p[0]=='brne')]
    assert sum(cycles[op] for op,arg in loop)==gap
for name,ops in func.items():
    if not name.startswith('rstream_'):continue
    _,g,space=name.split('_');g=int(g);space=int(space);t=0;outs=[];reads=[]
    for op,arg in ops:
        if op=='out' and arg.startswith('0x2e,'):outs.append(t)
        if op=='in' and arg.startswith('r20, 0x2e'):reads.append(t)
        t+=cycles[op]
    assert len(outs)==len(reads)==32
    assert all(b-a==space for a,b in zip(outs,outs[1:]))
    assert all(r-o==g for r,o in zip(reads,outs))
assert not re.search(r'\bsei\b',text), 'global interrupts must never be enabled'
Path('cycle-audit.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS: all TX, RX, CS and unrolled stream instruction counts; no SEI')
