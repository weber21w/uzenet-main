#!/usr/bin/env python3
"""Pass 37 validation: cached Build transforms, bitset aperture, safe compact simplification."""
from __future__ import annotations
import argparse, importlib.util, random, re, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; HDR=ROOT/'maps'/'build_map_e1l1.h'; GEN=ROOT/'tools'/'gen_build_map.py'

def must(text,needle,where):
    if needle not in text: raise SystemExit(f'pass37: missing {needle!r} in {where}')

def macro(text,name):
    m=re.search(rf'^#define\s+{re.escape(name)}\s+(\d+)u?\s*$',text,re.M)
    if not m: raise SystemExit(f'pass37: missing {name}')
    return int(m.group(1))

def load_gen():
    sp=importlib.util.spec_from_file_location('gbm37',GEN)
    m=importlib.util.module_from_spec(sp); assert sp.loader; sp.loader.exec_module(m); return m

def original_loops(sectors,walls,xy,sid,g):
    wp,wn=sectors[sid][:2]; loops=[]; start=wp
    for wi in range(wp,wp+wn):
        if walls[wi][2]!=wi+1:
            loop=[]
            for j in range(start,wi+1):
                w=walls[j]; ns=w[4] if (w[4]>=0 and not (w[5]&1)) else g.SOLID_SECTOR
                loop.append((xy[j][0],xy[j][1],ns))
            loops.append(loop);start=wi+1
    return loops

def simp_loops(simp,ranges,sid):
    first,count=ranges[sid]; loops=[]; cur=[]
    for i in range(first,first+count):
        x,y,ns,end,_sid=simp[i]; cur.append((x,y,ns))
        if end: loops.append(cur);cur=[]
    if cur: raise SystemExit(f'pass37: unterminated simplified loop sector {sid}')
    return loops

def inside(loops,x,y):
    odd=False
    for loop in loops:
        n=len(loop)
        for i in range(n):
            x1,y1,_=loop[i];x2,y2,_=loop[(i+1)%n]
            if (y1>y)!=(y2>y):
                xi=x1+(x2-x1)*(y-y1)/(y2-y1)
                if xi>x: odd=not odd
    return odd

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--grp',type=Path,required=True); a=ap.parse_args()
    c=SRC.read_text(); h=HDR.read_text(); g=load_gen()
    must(c,'static BuildViewPoint build_view_cache[BUILD_MAX_SECTOR_WALLS];','UzeDuke.c')
    must(c,'static uint8_t build_depth_head[BUILD_DEPTH_LISTS];','UzeDuke.c')
    must(c,'static void build_prepare_sector_view','UzeDuke.c')
    must(c,'static void build_render_wall_fast','UzeDuke.c')
    must(c,'static uint8_t clip_open_mask[DOOM_SCREEN_W/8u];','UzeDuke.c')
    must(c,'return clip_open_count==0u;','UzeDuke.c')
    must(c,'build_span_recip16','UzeDuke.c')
    must(c,'build_sector_flags_fast','UzeDuke.c')
    if 'build_sort_sector_walls' in c or 'build_wall_distance8' in c or 'build_wall_order[' in c:
        raise SystemExit('pass37: Pass36 insertion-sort renderer remains')

    raw=g.extract_grp(a.grp,'E1L1.MAP'); start,sectors,walls,sprites=g.parse_map(raw)
    xs=[w[0] for w in walls];ys=[-w[1] for w in walls]
    crx=(min(xs)+max(xs))//2;cry=(min(ys)+max(ys))//2
    cwx=g.iround_div(crx,g.XY_WORLD_DIV);cwy=g.iround_div(cry,g.XY_WORLD_DIV)
    pcx=cwx*g.XY_WORLD_DIV;pcy=cwy*g.XY_WORLD_DIV
    xy=[(g.iround_div(w[0]-pcx,g.XY_COMPACT_DIV),g.iround_div((-w[1])-pcy,g.XY_COMPACT_DIV)) for w in walls]
    simp,ranges,zr,col=g.simplify_compact_walls(sectors,walls,xy)
    if (len(walls),len(simp),zr,col)!=(1937,1789,101,47):
        raise SystemExit(f'pass37: unexpected simplification {(len(walls),len(simp),zr,col)}')
    if macro(h,'BUILD_WALL_COUNT')!=1789 or macro(h,'BUILD_MAX_SECTOR_WALLS')!=61:
        raise SystemExit('pass37: generated wall-count macros wrong')
    if macro(h,'BUILD_SECTOR_COUNT')!=317 or macro(h,'BUILD_SECTOR_COUNT_OVERFLOW_COUNT')!=2:
        raise SystemExit('pass37: sector identity/count packing changed unexpectedly')

    # Simplification must preserve loop topology and point-in-sector classification.
    rng=random.Random(0xE1_1_37)
    for sid in range(len(sectors)):
        ol=original_loops(sectors,walls,xy,sid,g); sl=simp_loops(simp,ranges,sid)
        if len(ol)!=len(sl): raise SystemExit(f'pass37: loop count changed sector {sid}')
        for loop in sl:
            if len(loop)<3: raise SystemExit(f'pass37: short loop sector {sid}')
            for i,(x1,y1,ns1) in enumerate(loop):
                x2,y2,ns2=loop[(i+1)%len(loop)]
                if len(loop)>3 and (x1,y1)==(x2,y2): raise SystemExit(f'pass37: removable zero edge remains sector {sid}')
                x3,y3,_=loop[(i+2)%len(loop)]
                if len(loop)>3 and ns1==ns2 and (x2-x1)*(y3-y2)-(y2-y1)*(x3-x2)==0 and (x2-x1)*(x3-x2)+(y2-y1)*(y3-y2)>0:
                    raise SystemExit(f'pass37: mergeable collinear edge remains sector {sid}')
        pts=[p[:2] for lp in ol for p in lp]
        mnx=min(x for x,y in pts);mxx=max(x for x,y in pts);mny=min(y for x,y in pts);mxy=max(y for x,y in pts)
        for _ in range(12):
            x=rng.uniform(mnx-1,mxx+1)+0.12345;y=rng.uniform(mny-1,mxy+1)+0.34567
            if inside(ol,x,y)!=inside(sl,x,y): raise SystemExit(f'pass37: point classification changed sector {sid}')

    # Important E1L1 topology remains by sector ID after wall renumbering.
    def neighbors(sid):
        f,n=ranges[sid]; return {simp[i][2] for i in range(f,f+n) if simp[i][2]<len(sectors)}
    for a0,b0 in ((182,261),(261,182),(185,184),(184,185)):
        if b0 not in neighbors(a0): raise SystemExit(f'pass37: topology lost {a0}->{b0}')
    se11=[sp for sp in sprites if sp[4]==g.SECTOREFFECTOR and sp[20]==g.SE_SWING]
    if {sp[13] for sp in se11 if sp[21]==221}!={145,146}: raise SystemExit('pass37: theater door IDs changed')

    # Reciprocal quotient is exact after at most the one correction used by C.
    for d in range(2,128):
        r=65536//d
        for ady in range(0,65536,97):
            q=(ady*r)>>16;rem=ady-q*d
            if rem>=d:q+=1;rem-=d
            if q!=ady//d or rem!=ady%d: raise SystemExit(f'pass37: reciprocal divide mismatch {ady}/{d}')

    with tempfile.TemporaryDirectory(prefix='uzeduke-p37-') as td:
        out=Path(td)/'build_map_e1l1.h'
        cp=subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.PIPE,text=True)
        if out.read_bytes()!=HDR.read_bytes(): raise SystemExit('pass37: generated header differs')
        must(cp.stdout,'1937 source walls -> 1789 compact walls','generator output')
        must(cp.stdout,'compact simplification: removed 101 zero-length + 47 collinear walls','generator output')
        must(cp.stdout,'packed Build geometry/start estimate: 10378 bytes','generator output')

    # Reuse Pass29's strict host compiler matrix without its old wall-count assertions.
    sp=importlib.util.spec_from_file_location('p29',ROOT/'tools'/'check_pass29.py')
    p29=importlib.util.module_from_spec(sp); assert sp.loader; sp.loader.exec_module(p29); p29.host_compile()
    print('pass37: E1L1 compact walls 1937 -> 1789; all 317 sector IDs preserved')
    print('pass37: cached per-sector transforms + O(n) depth lists replace insertion sorting')
    print('pass37: 128-bit open-column mask and O(1) full-screen closure enabled')
    print('pass37: back-sector sky/slope + door roles use packed direct lookup tables')
    print('pass37: reciprocal span division validated; strict host compile matrix passed')

if __name__=='__main__': main()
