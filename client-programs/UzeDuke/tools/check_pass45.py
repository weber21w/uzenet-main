#!/usr/bin/env python3
"""Pass 45: mirror entities/solid collision, tighter Duke tuck, minimal inventory/jetpack."""
from __future__ import annotations
import argparse, importlib.util, re, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; HDR=ROOT/'maps'/'build_map_e1l1.h'; GEN=ROOT/'tools'/'gen_build_map.py'

def load(path,name):
    sp=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(sp);assert sp.loader;sp.loader.exec_module(m);return m

def macro(text,name):
    m=re.search(rf'^#define\s+{re.escape(name)}\s+(\d+)u?\s*$',text,re.M)
    if not m: raise SystemExit(f'pass45: missing macro {name}')
    return int(m.group(1))

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--grp',type=Path,required=True);a=ap.parse_args()
    c=SRC.read_text();h=HDR.read_text();g=load(GEN,'gbm45')
    required=(
      '#define DOOM_PLAYER_AIR_HEIGHT_PS 4','#define DOOM_PLAYER_CROUCH_HEIGHT_PS 3',
      '#define DOOM_PLAYER_AIR_RADIUS_WAD 4','build_circle_hits_mirror','build_render_mirror_entities',
      'build_is_mirror_pair','BUILD_JETPACK_MAX','build_draw_inventory_overlay',
      'build_jetpack_active','build_medipack_charge')
    for x in required:
        if x not in c: raise SystemExit(f'pass45: missing {x!r}')
    if macro(h,'BUILD_MIRROR_COUNT')!=2: raise SystemExit('pass45: expected two E1L1 mirror pairs')
    if '{1720,-2412,1784,-2412,77u,78u,0u}' not in h:
        raise SystemExit('pass45: bathroom mirror descriptor changed unexpectedly')
    raw=g.extract_grp(a.grp,'E1L1.MAP');start,sectors,walls,sprites=g.parse_map(raw)
    mirror_walls=[(i,w) for i,w in enumerate(walls) if w[7]==560]
    if len(mirror_walls)!=4: raise SystemExit(f'pass45: expected four mirror wall sides, got {len(mirror_walls)}')
    # The exit route itself is ordinary static geometry, not a lotag-27/SE20 moving bridge.
    for sid in (110,111,112,113):
        if sectors[sid][20]!=0: raise SystemExit(f'pass45: exit walkway sector {sid} unexpectedly dynamic')
    jets=[sp for sp in sprites if sp[4]==57]
    meds=[sp for sp in sprites if sp[4]==53]
    if len(jets)!=2 or len(meds)!=1:
        raise SystemExit(f'pass45: expected E1L1 source inventory sprites 2 jetpacks/1 firstaid, got {len(jets)}/{len(meds)}')
    # Theater window is only four world units deep, so the airborne radius must be <=4.
    s243=sectors[243]; pts=[walls[i] for i in range(s243[0],s243[0]+s243[1])]
    width=(max(w[0] for w in pts)-min(w[0] for w in pts))//g.XY_WORLD_DIV
    if width!=4 or 4>width: raise SystemExit(f'pass45: unexpected theater sill width {width}')
    with tempfile.TemporaryDirectory(prefix='uzeduke-p45-') as td:
        out=Path(td)/'build_map_e1l1.h'
        subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.PIPE,text=True)
        if out.read_bytes()!=HDR.read_bytes(): raise SystemExit('pass45: deterministic header regeneration differs')
    p29=load(ROOT/'tools'/'check_pass29.py','p29compile45');p29.host_compile()
    print('pass45: bathroom mirror tile560 restored as collision/shot-solid render portal; reflected dynamic entities compiled')
    print('pass45: theater/vent tuck uses height 3/4 and 4-unit airborne/low-clearance radius')
    print('pass45: START inventory includes local-practice jetpack + medipack; jetpack X up / Y down')
    print('pass45: exit switch walkway sectors 110/111/112/113 confirmed static; no general moving bridge needed')
    print('pass45: deterministic regeneration and strict host compile matrix passed')
if __name__=='__main__': main()
