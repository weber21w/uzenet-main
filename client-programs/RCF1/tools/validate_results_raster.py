"""Execute the actual analysis shader; check mixed tiles and six-cycle pixels."""
from pathlib import Path
import re, random
R=Path(__file__).resolve().parents[1]
s=(R/'videoModeRcProAm/results_raster.inc').read_text()
code=[]; labels={}
for line in re.sub(r'/\*.*?\*/','',s,flags=re.S).splitlines():
    line=line.strip()
    if not line or line.startswith('.global'): continue
    if line.endswith(':'): labels[line[:-1]]=len(code)
    else: code.append(line)
labels['.Lscanline_done']=len(code)
colors=[0,255,3,16,128,146]
def run(ids,py):
    regs=[0]*32; mem=bytes((i*37+i//64*13)&255 for i in range(2048))
    def rr(n): return {'XL':26,'XH':27,'ZL':30,'ZH':31}.get(n,int(n[1:]) if n.startswith('r') else -1)
    def word(i): return regs[i]+256*regs[i+1]
    def putword(i,v): regs[i]=v&255; regs[i+1]=(v>>8)&255
    def imm(v):
        if v=='lo8(rcp_results_tiles)': return 0
        if v=='hi8(rcp_results_tiles)': return 0x40
        return int(v,0)
    putword(4,0x100+py*8); regs[21]=255; regs[22]=64
    putword(26,word(4)+(ids[0]&127)*64+1 if ids[0]&128 else 0)
    regs[16]=mem[(ids[0]&127)*64+py*8] if ids[0]&128 else colors[ids[0]]
    pc=labels['rcproam_vm_analysis_ram_target' if ids[0]&128 else 'rcproam_vm_analysis_rom_target']
    cycles=0; c=z=t=False; pixels=[]; read=1
    while pc<len(code):
        op,*rest=code[pc].split(None,1); args=[a.strip() for a in rest[0].split(',')] if rest else []
        pc+=1
        cost=2 if op in ('rjmp','ld','mul') else 3 if op=='lpm' else 1
        if op=='out':
            if args[0]=='PIXOUT': pixels.append((cycles,regs[rr(args[1])]))
        elif op=='in': regs[rr(args[0])]=ids[read] if read<len(ids) else 0; read+=1
        elif op=='ldi': regs[rr(args[0])]=imm(args[1])
        elif op=='mov': regs[rr(args[0])]=regs[rr(args[1])]
        elif op=='movw':
            a,b=map(rr,args); regs[a:a+2]=regs[b:b+2]
        elif op=='ld':
            a=rr(args[0]); v=word(26); regs[a]=mem[v-0x100] if 0x100<=v<0x900 else 0; putword(26,v+1)
        elif op=='lpm':
            v=word(30)-0x4000; regs[rr(args[0])]=colors[v] if 0<=v<len(colors) else 0
        elif op=='mul':
            a,b=map(rr,args); v=regs[a]*regs[b]; putword(0,v); z=v==0; c=bool(v&32768)
        elif op in ('add','adc','subi','andi'):
            a=rr(args[0]); b=imm(args[1]) if op in ('subi','andi') else regs[rr(args[1])]
            v=regs[a]+b+(int(c) if op=='adc' else 0) if op in ('add','adc') else regs[a]-b if op=='subi' else regs[a]&b
            regs[a]=v&255; z=regs[a]==0
            if op!='andi': c=v>255 or v<0
        elif op=='bst': t=bool(regs[rr(args[0])]&(1<<imm(args[1])))
        elif op=='dec':
            a=rr(args[0]); regs[a]=(regs[a]-1)&255; z=regs[a]==0
        elif op=='cpse':
            if regs[rr(args[0])]==regs[rr(args[1])]: pc+=1; cost+=1
        elif op in ('breq','brne','brts'):
            take=z if op=='breq' else not z if op=='brne' else t
            if take: pc=labels[args[0]]; cost+=1
        elif op=='rjmp': pc=labels[args[0]]
        elif op!='nop': raise AssertionError(op)
        cycles+=cost
        assert cycles<2000,'shader failed to terminate'
    want=[]
    for tile in ids:
        want.extend(mem[(tile&127)*64+py*8:(tile&127)*64+py*8+8] if tile&128 else [colors[tile]]*8)
    assert [v for _,v in pixels]==want,(ids,py,len(pixels))
    assert all(b[0]-a[0]==6 for a,b in zip(pixels,pixels[1:])),(ids,py,pixels)
    assert regs[24]==0
rng=random.Random(4)
rows=[[0]*28,[255&159]*28,([0,128,1,159]*7),([128,0,159,5]*7)]
rows += [[rng.choice(list(range(6))+list(range(128,160))) for _ in range(28)] for _ in range(100)]
for py in range(8):
    for ids in rows: run(ids,py)
print('PASS actual analysis shader: 832 mixed rows, exact pixels, six-cycle spacing, zero register and bounded loop')
