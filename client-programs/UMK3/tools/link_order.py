"""Place C functions so that more CALL/JMP relax to RCALL/RJMP.

The ATmega644 reaches +-4 KB with RCALL/RJMP, two bytes shorter than
CALL/JMP. A first link with one section per function gives each function's
size and every call site. A seeded annealing search then orders the sections
to keep caller and callee within reach; the result is spliced into the
default avr5 linker script just before its catch-all *(.text.*), so the
vectors, progmem tables, init code and handwritten assembly keep their places.

The mixer's page-aligned tables (three.o) follow the C tables in flash, so
whatever the C tables leave of a 256-byte page is padding. pack() picks the
C tables that go before the mixer's so that padding is as small as can be.
"""
import bisect,math,random,re
import numpy as np


def sections(map_text):
    """Function sections as (input-section pattern, address, size)."""
    m=map_text[map_text.index('Linker script and memory map'):]
    out=[]
    for name,addr,size,source in re.findall(r'^ (\.text\.\S+)\s*\n?\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)',m,re.M):
        if not int(size,16):continue
        lib=re.search(r'(lib\w+\.a)\((\w+\.o)\)$',source)
        pattern=f'*{lib.group(1)}:{lib.group(2)}({name})' if lib else f'*({name})'
        out.append((pattern,int(addr,16),int(size,16)))
    return out


def sites(disassembly,secs):
    """Cross-section CALL/JMP/RCALL/RJMP sites as (caller, offset, callee, offset)."""
    starts=sorted((a,n,s) for n,a,s in secs);keys=[a for a,_,_ in starts]
    def owner(x):
        i=bisect.bisect_right(keys,x)-1
        if i>=0 and starts[i][0]<=x<starts[i][0]+starts[i][2]:return starts[i]
    out=[]
    for line in disassembly.splitlines():
        m=re.match(r'\s+([0-9a-f]+):\s+(?:call|rcall|jmp|rjmp)\s+(?:0x)?([0-9a-f]+|\.[+-]\d+)',line)
        if not m:continue
        src=int(m.group(1),16);t=m.group(2)
        dst=src+2+int(t[1:]) if t.startswith('.') else int(t,16)
        a,b=owner(src),owner(dst)
        if a and b and a[1]!=b[1]:out.append((a[1],src-a[0],b[1],dst-b[0]))
    return out


def order(map_text,disassembly,seed=1,iterations=300000):
    secs=sections(map_text);size={};names=[]
    for n,a,z in secs:
        if n in size:size[n]+=z
        else:size[n]=z;names.append(n)
    calls=sites(disassembly,secs);base=min(a for _,a,_ in secs)
    N=len(names);index={n:i for i,n in enumerate(names)}
    A=np.array([index[a] for a,_,_,_ in calls]);OA=np.array([o+2 for _,o,_,_ in calls])
    B=np.array([index[b] for _,_,b,_ in calls]);OB=np.array([o for _,_,_,o in calls])
    sz=np.array([size[n] for n in names])
    def far(o):
        p=np.empty(N,dtype=np.int64);p[o]=base+np.concatenate(([0],np.cumsum(sz[o])[:-1]))
        d=(p[B]+OB)-(p[A]+OA)
        return int(((d<-4096)|(d>4094)).sum())
    current=np.arange(N);cost=far(current);start=cost;best,best_order=cost,current.copy()
    rnd=random.Random(seed);T=2.0;cool=(0.03/2.0)**(1/iterations)
    for _ in range(iterations):
        o=current.copy();i,j=rnd.randrange(N),rnd.randrange(N);r=rnd.random()
        if r<0.4:o[i],o[j]=o[j],o[i]
        elif r<0.8:o=np.insert(np.delete(o,i),j,o[i])
        else:
            k=min(N,i+rnd.randrange(2,12));block=o[i:k];rest=np.delete(o,range(i,k))
            j=rnd.randrange(len(rest)+1);o=np.concatenate((rest[:j],block,rest[j:]))
        c=far(o)
        if c<=cost or rnd.random()<math.exp((cost-c)/T):
            current,cost=o,c
            if c<best:best,best_order=c,o.copy()
        T=max(0.03,T*cool)
    return [names[n] for n in best_order],dict(far_calls_before=start,far_calls_after=best,sections=N,call_sites=len(calls),seed=seed,iterations=iterations)


def script(default_script,ordered):
    anchor='    *(.text.*)\n'
    assert default_script.count(anchor)==1,'avr5 default script changed'
    return default_script.replace(anchor,''.join(f'    {p}\n' for p in ordered)+anchor)


def pack(map_text,aligned='three.o',page=256):
    """Order the per-table .progmem.data.* sections around the page-aligned
    tables of `aligned`: returns (patterns before, padding before, padding
    before as linked)."""
    m=map_text[map_text.index('Linker script and memory map'):]
    start=int(re.search(r'0x([0-9a-f]+)\s+__trampolines_end = \.',m).group(1),16)
    tables=[(name,int(size,16)) for name,size in re.findall(r'^ (\.progmem\.data\.\S+)\s*\n?\s+0x[0-9a-f]+\s+0x([0-9a-f]+)\s+\S+',m,re.M) if int(size,16)]
    first=re.search(r'^ \.progmem\.data\s+0x([0-9a-f]+)\s+0x[0-9a-f]+\s+\S*'+re.escape(aligned)+'$',m,re.M)
    assert first and len({n for n,_ in tables})==len(tables)
    linked=int(first.group(1),16)-start-sum(z for _,z in tables)
    # Subset sums: reach[t] holds one subset of tables totalling t bytes.
    reach={0:()}
    for k,(_,z) in enumerate(tables):
        for t,subset in list(reach.items()):
            reach.setdefault(t+z,subset+(k,))
    pad=lambda t:-(start+t)%page
    best=min(reach,key=lambda t:(pad(t),t))
    return [f'*(.progmem.data.{tables[k][0][len(".progmem.data."):]})' for k in reach[best]],pad(best),linked


def place_progmem(script_text,before,aligned='three.o'):
    anchor='    *(.progmem.*)\n'
    assert script_text.count(anchor)==1,'avr5 default script changed'
    return script_text.replace(anchor,''.join(f'    {p}\n' for p in before)+f'    *{aligned}(.progmem.data)\n'+anchor)
