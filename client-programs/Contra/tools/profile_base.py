"""Where the clocks go in a window of the Base 1 play-through (fields FROM..TO)."""
import sys,bisect,random,collections
import compare_base as N
from base_core import Core
from check_base import Run,D,E
lo,hi=int(sys.argv[1]),int(sys.argv[2])
c=Core();c.load(N.start());r=Run();y=r.sym;a=r.a
def cell(ad):
    if ad in c.info['single']:return y[f'nes_{ad:03x}']
    for k,v in c.info['kinds'].items():
        for s,f in v['fields'].items():
            if 0<=ad-int(s,16)<v['count']:return y[f'nes_{k}']+f+(ad-int(s,16))*v['stride']
plan,states,_=N.play(c,N.start(),hi+1,2,0x13)
def done():a.command('STEP_INTO');a.command('RUN_TO %d'%(r.code['BaseLogicDone']//2));a.wait()
try:
    done()
    cells={ad:cell(ad) for ad in c.map if cell(ad)}
    for ad,p in cells.items():a.command(f'WRITE_MEM SRAM {p} {states[0][ad]}')
    late=0;stats=collections.Counter()
    for k in range(hi):
        if k==lo:
            f,d,l=(r.ram(n,2) for n in('base_fields','base_presented','base_late'));cy=a.command('SD_STATUS')['cpu_cycle'];a.command('PROFILE CLEAR');a.command('PROFILE ON')
        a.command(f'WRITE_MEM SRAM {cells[0xb0]} 128');a.command(f'WRITE_MEM SRAM {cells[0xaa]} 19')
        if k==0 or plan[k][0]!=plan[k-1][0]:r.pads(plan[k][0])
        done()
    a.command('PROFILE OFF');cy=a.command('SD_STATUS')['cpu_cycle']-cy
    print('fields',r.ram('base_fields',2)-f,'pictures',r.ram('base_presented',2)-d,'late',r.ram('base_late',2)-l,'room',r.ram('nes_064'),states[hi][0x64])
    lab=sorted((v//2,n) for n,v in r.code.items() if v<0x10000);ad=[x for x,_ in lab];b=collections.Counter();raw={};w=(D/'BASE.bin').stat().st_size//2
    for s in range(0,w,48):
        for q in a.command(f'READ_PROFILE {s} {min(48,w-s)}')['samples']:
            if q['cycles']:raw[q['pc']]=q['cycles'];b[lab[bisect.bisect_right(ad,q['pc'])-1][1]]+=q['cycles']
    n=hi-lo
    import json;(E/'raw.json').write_text(json.dumps([n,raw]))
    for k,v in b.most_common(40):print(f'{k:28s}{v/n:9.0f} per field')
    r.shot('profile')
finally:r.close()
