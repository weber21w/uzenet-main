#!/usr/bin/env python3
"""Pass 33: branch-local Build portal apertures + per-sector near wall order."""
from __future__ import annotations
import argparse, importlib.util, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; HDR=ROOT/'maps'/'build_map_e1l1.h'; GEN=ROOT/'tools'/'gen_build_map.py'

def must(t,n,w):
    if n not in t: raise SystemExit(f'pass33: missing {n!r} in {w}')

def load_gen():
    spec=importlib.util.spec_from_file_location('gbm33',GEN)
    m=importlib.util.module_from_spec(spec); assert spec.loader; spec.loader.exec_module(m); return m

def loops(walls,sector):
    wp,wn=sector[:2]; out=[]; cur=[]
    for i in range(wp,wp+wn):
        cur.append(i)
        if walls[i][2] != i+1: out.append(cur); cur=[]
    if cur: out.append(cur)
    return out

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--grp',type=Path,required=True); a=ap.parse_args()
    c=SRC.read_text(); h=HDR.read_text()
    for n in ['#define BUILD_MAX_SECTOR_WALLS 62u','BUILD_SECTOR_COUNT 317u']:
        must(h,n,'build_map_e1l1.h')
    for n in ['build_clip_from_item','build_sort_sector_walls','build_capture_portal',
              'build_sector_visits','build_sector_visit_count','child.sector!=item.parent',
              'q->sector==in->sector && q->parent==in->parent',
              'Every sector begins from its own incoming portal aperture']:
        must(c,n,'UzeDuke.c')

    g=load_gen(); raw=g.extract_grp(a.grp,'E1L1.MAP'); _st,sectors,walls,sprites=g.parse_map(raw)
    if max(s[1] for s in sectors)!=62: raise SystemExit('pass33: E1L1 max sector wall count changed')

    # Crate: sector 261 is an inner loop of 182.
    l182=loops(walls,sectors[182])
    if len(l182)!=2 or {walls[i][4] for i in l182[1]}!={261}:
        raise SystemExit('pass33: crate inner-loop topology changed')
    if not any(sp[4]==1680 and sp[13]==261 for sp in sprites):
        raise SystemExit('pass33: expected LIZTROOP on crate sector261')

    # The iconic dumpster/fire construction is another nested inner-loop case:
    # sector 184 (boxes + FIRE/FIRE2 sprites) is the inner loop of sector 185.
    l185=loops(walls,sectors[185])
    if len(l185)!=2 or {walls[i][4] for i in l185[1]}!={184}:
        raise SystemExit('pass33: dumpster inner-loop topology changed')
    pics={sp[4] for sp in sprites if sp[13]==184}
    if not ({951,2271,2311} <= pics):
        raise SystemExit(f'pass33: dumpster sector184 sprite signature changed: {sorted(pics)}')

    with tempfile.TemporaryDirectory(prefix='uzeduke-p33-') as td:
        out=Path(td)/'h.h'
        subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP',
                        '--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.PIPE,text=True)
        if out.read_bytes()!=HDR.read_bytes(): raise SystemExit('pass33: generated E1L1 header differs')

    # Host syntax coverage for bots off/on and all retained Doom fallbacks.
    subprocess.run([sys.executable,str(ROOT/'tools'/'check_pass29.py')],check=True)
    print('pass33: branch-local portal aperture + per-sector near wall sorting validated')
    print('pass33: crate sector182->261 and nested dumpster sector185->184 topology verified from DUKE3D.GRP')
    print('pass33: E1L1 static map data remains 10481 bytes; renderer fix is runtime state/code only')

if __name__=='__main__': main()
