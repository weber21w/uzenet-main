"""Experiment: cluster foreground call edges without changing instructions.

Generate a complete AVR5 linker script from the toolchain's own template.
Cycle-counted objects stay in their original leading order. Production does
not use the result until raster and emulator checks have passed.
"""
from pathlib import Path
import subprocess,re,json,random
import numpy as np
from check_fixed_raster import sections
ROOT=Path(__file__).resolve().parents[1]
AVR=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain')
OUT=ROOT/'build/missing-gameplay/layout'
def main():
    live=sections(OUT/'Gauntlet.map')
    fixed=('uzeboxVideoEngineCore.o','sound.o','spiram.o','nes-cache.o','uzeboxCore.o','uzeboxVideoEngine.o')
    fixed_keys={k for k in live if k[0] in fixed or k==('video-init.o','.text.NesCachePair')}
    nodes=[k for k in live if k[1].startswith('.text.') and k not in fixed_keys]
    nodes.sort(key=lambda k:live[k][0]);idx={k:i for i,k in enumerate(nodes)}
    syms={v[2]:int(v[0],16) for line in subprocess.check_output([str(AVR/'bin/avr-nm'),'-n',str(OUT/'Gauntlet.elf')],text=True).splitlines() if len(v:=line.split())==3}
    def owner(a):return next((k for k in nodes if live[k][0]<=a<sum(live[k])),None)
    edges=[];parent=list(range(len(nodes)))
    def find(n):
        while parent[n]!=n:n=parent[n]
        return n
    for obj in sorted(set(k[0] for k in nodes)):
        path=ROOT/'default'/obj
        if not path.exists():continue
        current=None
        for line in subprocess.check_output([str(AVR/'bin/avr-objdump'),'-r',str(path)],text=True).splitlines():
            m=re.match(r'RELOCATION RECORDS FOR \[(.+)\]:',line)
            if m:current=(obj,m[1])
            m=re.match(r'([0-9a-f]{8})\s+(R_AVR_CALL|R_AVR_13_PCREL|R_AVR_7_PCREL)\s+([^+\s]+)',line)
            if m and current in idx:
                target=m[3];key=(obj,target) if target.startswith('.text') else owner(syms.get(target,-1))
                if key in idx and key!=current:
                    if m[2]=='R_AVR_CALL':edges.append((idx[current],idx[key],int(m[1],16)))
                    else:parent[find(idx[current])]=find(idx[key])
    groups={}
    for i in range(len(nodes)):groups.setdefault(find(i),[]).append(i)
    groups=list(groups.values());groupof={n:i for i,g in enumerate(groups) for n in g}
    inside={};sizes=[]
    for group in groups:
        size=0
        for n in group:inside[n]=size;size+=live[nodes[n]][1]
        sizes.append(size)
    edges=[(groupof[a],groupof[b],offset+inside[a]-inside[b]) for a,b,offset in edges]
    sizes=np.array(sizes,dtype=np.int32)
    sources,targets,offsets=np.array(edges,dtype=np.int32).T
    def score(order):
        pos=np.empty(len(groups),dtype=np.int32);pos[order]=np.cumsum(sizes[order])-sizes[order]
        distance=np.abs(pos[sources]+offsets-pos[targets])
        # Smooth shoulder guides clusters before edges reach RCALL range.
        return (distance<4030).sum()+.10*np.minimum(1.,np.maximum(0.,(7000.-distance)/3000.)).sum()
    rng=np.random.default_rng(42);order=np.arange(len(groups));current=score(order);best=current;bestorder=order.copy();initial=current
    for n in range(500000):
        i,j=rng.integers(0,len(groups),2)
        candidate=order.copy();candidate[i],candidate[j]=candidate[j],candidate[i]
        value=score(candidate);temperature=max(.04,2*(1-n/500000))
        if value>=current or rng.random()<np.exp((value-current)/temperature):order=candidate;current=value
        if current>best:best=current;bestorder=order.copy()
    script=(AVR/'avr/lib/ldscripts/avr5.x').read_text()
    lines=[f'    {obj}({sec})' for obj,sec in sorted((k for k in fixed_keys if k[1].startswith('.text.')),key=lambda k:live[k][0])]
    for i in bestorder:
        for n in groups[i]:
            obj,sec=nodes[n];lines.append(f'    {obj}({sec})' if (ROOT/'default'/obj).exists() else f'    *({sec})')
    script=script.replace('     *(.text.*)','\n'.join(lines)+'\n     *(.text.*)')
    script=script.replace('  .data          :','  .video 0x800100 (NOLOAD) : { KEEP(*(.video)) }\n  .data          :')
    script+='\n'+'\n'.join(x for x in (ROOT/'default/video-memory.ld').read_text().splitlines() if x.startswith(('ASSERT','PROVIDE')))+'\n'
    (OUT/'ordered.ld').write_text(script)
    report=dict(sections=len(nodes),edges=len(edges),initial_score=float(initial),final_score=float(best),estimated_saved_bytes=round(2*(best-initial)))
    (OUT/'plan.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
if __name__=='__main__':main()
