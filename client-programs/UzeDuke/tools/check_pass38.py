#!/usr/bin/env python3
"""Pass 38 validation: exact intra-bin ordering and portal-walk Build hitscan."""
from __future__ import annotations
import argparse, importlib.util, math, random, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; GEN=ROOT/'tools'/'gen_build_map.py'

def must(text,needle,where):
    if needle not in text: raise SystemExit(f'pass38: missing {needle!r} in {where}')

def load_gen():
    sp=importlib.util.spec_from_file_location('gbm38',GEN)
    m=importlib.util.module_from_spec(sp); assert sp.loader; sp.loader.exec_module(m); return m

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--grp',type=Path,required=True); a=ap.parse_args()
    c=SRC.read_text()
    for needle in ('static uint8_t build_depth_key[BUILD_MAX_SECTOR_WALLS];',
                   'build_depth_key[cur]<=key',
                   'static uint16_t build_trace_shot_3d_t10',
                   'static uint16_t build_frac_t10',
                   'Nine SSG pellets share exactly one origin'):
        must(c,needle,'UzeDuke.c')
    # The 64-sample loop must be confined to the non-Build #else branch.
    p=c.index('static uint16_t doom_trace_shot_3d_t10')
    b=c.index('#if DOOM_BUILD_MAP',p); e=c.index('#else',b)
    if 't=(uint16_t)(t+16u)' in c[b:e]:
        raise SystemExit('pass38: sampled long-ray loop leaked into Build hitscan path')

    g=load_gen(); raw=g.extract_grp(a.grp,'E1L1.MAP'); start,sectors,walls,sprites=g.parse_map(raw)
    xs=[w[0] for w in walls]; ys=[-w[1] for w in walls]
    crx=(min(xs)+max(xs))//2; cry=(min(ys)+max(ys))//2
    cwx=g.iround_div(crx,g.XY_WORLD_DIV); cwy=g.iround_div(cry,g.XY_WORLD_DIV)
    pcx=cwx*g.XY_WORLD_DIV; pcy=cwy*g.XY_WORLD_DIV
    xy=[(g.iround_div(w[0]-pcx,g.XY_COMPACT_DIV),g.iround_div((-w[1])-pcy,g.XY_COMPACT_DIV)) for w in walls]
    simp,ranges,_,_=g.simplify_compact_walls(sectors,walls,xy)
    simpw=[(cwx+x*g.PRESCALE,cwy+y*g.PRESCALE,ns,end,sid) for x,y,ns,end,sid in simp]

    starts=[(g.iround_div(sp[0],g.XY_WORLD_DIV),g.iround_div(-sp[1],g.XY_WORLD_DIV),sp[13])
            for sp in sprites if sp[4]==g.APLAYER and sp[20]==1]
    if len(starts)!=7: raise SystemExit(f'pass38: expected 7 starts, got {len(starts)}')

    def trace(ax,ay,bx,by,ss):
        rx=bx-ax; ry=by-ay; cur=0.0; hops=0; tested=0
        while cur<1.0 and hops<48:
            hops+=1; first,count=ranges[ss]; loop_start=first
            best=2.0; back=g.SOLID_SECTOR
            for wi in range(first,first+count):
                tested+=1
                x1,y1,ns,end,_=simpw[wi]
                p2=loop_start if end else wi+1
                x2,y2,_,_,_=simpw[p2]
                if end: loop_start=wi+1
                sx=x2-x1; sy=y2-y1; den=rx*sy-ry*sx
                if not den: continue
                num=(x1-ax)*sy-(y1-ay)*sx; unum=(x1-ax)*ry-(y1-ay)*rx
                if den<0: den=-den; num=-num; unum=-unum
                if num<0 or num>den or unum<0 or unum>den: continue
                t=num/den
                if t<=cur+1/1024 or t>=best: continue
                best=t; back=ns
            if best>1.0 or back>=len(sectors): return hops,tested
            ss=back; cur=best+1/1024
        return hops,tested

    rng=random.Random(0xE1138); vals=[]
    for ax,ay,ss in starts:
        for _ in range(64):
            ang=rng.random()*math.tau
            vals.append(trace(ax,ay,ax+math.cos(ang)*2048,ay+math.sin(ang)*2048,ss))
    ah=sum(h for h,w in vals)/len(vals); aw=sum(w for h,w in vals)/len(vals)
    mh=max(h for h,w in vals); mw=max(w for h,w in vals)
    if ah>=4.0 or aw>=40.0 or mh>12 or mw>100:
        raise SystemExit(f'pass38: unexpected portal-walk workload avg={ah:.3f}/{aw:.2f}, max={mh}/{mw}')

    # Re-run all Pass 37 deterministic geometry and host compile checks.
    sp=importlib.util.spec_from_file_location('p37',ROOT/'tools'/'check_pass37.py')
    p37=importlib.util.module_from_spec(sp); assert sp.loader; sp.loader.exec_module(p37)
    old=sys.argv; sys.argv=[str(ROOT/'tools'/'check_pass37.py'),'--grp',str(a.grp)]
    try: p37.main()
    finally: sys.argv=old
    print(f'pass38: Build ray workload {len(vals)} rays avg {ah:.3f} sectors/{aw:.2f} walls, max {mh}/{mw}')
    print('pass38: exact intra-bin depth ordering + portal-walk hitscan validated')

if __name__=='__main__': main()
