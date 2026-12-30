#!/usr/bin/env python3
"""Pass 32 checks: Build inner loops + SE11 -> simple vertical doors."""
from __future__ import annotations
import argparse, importlib.util, re, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
GEN=ROOT/'tools'/'gen_build_map.py'; HEADER=ROOT/'maps'/'build_map_e1l1.h'
SRC=ROOT/'UzeDuke.c'

def must(text:str,needle:str,where:str)->None:
    if needle not in text: raise SystemExit(f'pass32: missing {needle!r} in {where}')

def load_gen():
    spec=importlib.util.spec_from_file_location('gbm32',GEN)
    m=importlib.util.module_from_spec(spec); assert spec.loader; spec.loader.exec_module(m); return m

def loop_area(walls, ids):
    a=0
    for i in ids:
        j=walls[i][2]
        a += walls[i][0]*walls[j][1]-walls[j][0]*walls[i][1]
    return a//2

def main()->None:
    ap=argparse.ArgumentParser(); ap.add_argument('--grp',type=Path); a=ap.parse_args()
    h=HEADER.read_text(); c=SRC.read_text(); gt=GEN.read_text()
    must(h,'#define BUILD_SIMPLE_DOOR_COUNT 11u','build_map_e1l1.h')
    must(h,'#define BUILD_DOOR_USE_COUNT 11u','build_map_e1l1.h')
    must(h,'#define DOOM_DOOR_STAY_MASK 2047u','build_map_e1l1.h')
    must(h,'145u,','build door sector table'); must(h,'146u,','build door sector table')
    must(h,'{1158,-2856,1536u}','theater door use pair')
    must(h,'{1158,-2792,1536u}','theater door use pair')
    must(c,'#if !DOOM_BUILD_MAP\n    if(!doom_front_facing(wx1,wy1,wx2,wy2)) return;','UzeDuke.c')
    must(c,'build_door_role_for_sector','UzeDuke.c')
    must(c,'doom_open_doors_mask(best_mask);','UzeDuke.c')
    must(c,'Swinging Build doors are deliberately represented as vertical Doom-style','UzeDuke.c')
    must(c,'Multiple edges from one containing sector can expose the same raised island','UzeDuke.c')
    must(gt,'SE_SWING=11','gen_build_map.py')
    must(gt,'sectors[s[13]][20]==23','gen_build_map.py')

    # Current strict host build/regression coverage from Pass31/29 still applies.
    subprocess.run([sys.executable,str(ROOT/'tools'/'check_pass31.py')],check=True)

    if a.grp:
        g=load_gen(); raw=g.extract_grp(a.grp,'E1L1.MAP'); _start,sectors,walls,sprites=g.parse_map(raw)
        # The first iconic rooftop/street crate is sector 261. Its portal is an
        # inner loop in sector 182 and therefore has the opposite winding from
        # sector 182's outer loop. This is the exact case Pass31 culled wrongly.
        s=sectors[182]; wp,wn=s[:2]
        loops=[]; cur=[]
        for i in range(wp,wp+wn):
            cur.append(i)
            if walls[i][2] != i+1:
                loops.append(cur); cur=[]
        if cur: loops.append(cur)
        if len(loops)!=2: raise SystemExit(f'pass32: sector182 expected 2 loops, got {len(loops)}')
        if not (loop_area(walls,loops[0])>0 and loop_area(walls,loops[1])<0):
            raise SystemExit('pass32: sector182 loop winding no longer outer+/inner-')
        if {walls[i][4] for i in loops[1]} != {261}:
            raise SystemExit('pass32: sector182 inner loop no longer portals exclusively to crate sector261')
        # LIZTROOP on the crate: tile 1680, position inside sector261.
        if not any(sp[4]==1680 and sp[13]==261 for sp in sprites):
            raise SystemExit('pass32: expected E1L1 first LIZTROOP on sector261')
        # Theater entrance is the paired SE11/sector-tag23 channel 221 set.
        theater=[sp for sp in sprites if sp[4]==g.SECTOREFFECTOR and sp[20]==g.SE_SWING and sp[21]==221]
        if sorted(sp[13] for sp in theater)!=[145,146]:
            raise SystemExit(f'pass32: theater SE11 pair changed: {[sp[13] for sp in theater]}')
        with tempfile.TemporaryDirectory(prefix='uzeduke-p32-') as td:
            out=Path(td)/'h.h'
            cp=subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.PIPE,text=True)
            if out.read_bytes()!=HEADER.read_bytes(): raise SystemExit('pass32: generated header differs')
            must(cp.stdout,'SE 11 swing leaves simplified as vertical doors: 11 in 7 groups','generator output')
            must(cp.stdout,'packed Build geometry/start estimate: 10481 bytes','generator output')

    print('pass32: Build inner-loop backface rejection removed; sector182 inner portal loop can expose crate sector261')
    print('pass32: 11 SE11 swing leaves convert to 7 paired/single Doom-style vertical-door groups')
    print('pass32: E1L1 generated static payload 10481 bytes; theater entrance is sectors145/146, channel221')

if __name__=='__main__': main()
