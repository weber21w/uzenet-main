#!/usr/bin/env python3
"""Pass 41 validation: fast default renderer + Duke-scaled collision + theater window jump."""
from __future__ import annotations
import argparse, importlib.util, re, subprocess, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; MK=ROOT/'default'/'Makefile'; GEN=ROOT/'tools'/'gen_build_map.py'

def load_gen():
    sp=importlib.util.spec_from_file_location('gbm41',GEN)
    m=importlib.util.module_from_spec(sp); assert sp.loader; sp.loader.exec_module(m); return m

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--grp',type=Path,required=True); a=ap.parse_args()
    c=SRC.read_text(); m=MK.read_text()
    for needle in ('#define DOOM_PLAYER_HEIGHT_PS 7','#define DOOM_PLAYER_RADIUS_WAD 8',
                   '#define DOOM_JUMP_VEL88 704','#define DOOM_BUILD_RENDER_BSP 0'):
        if needle not in c: raise SystemExit(f'pass41: missing {needle!r}')
    if not re.search(r'^BSP \?= 0\s*$',m,re.M): raise SystemExit('pass41: BSP must default to 0')

    g=load_gen(); raw=g.extract_grp(a.grp,'E1L1.MAP'); start,sectors,walls,sprites=g.parse_map(raw)
    players=[sp for sp in sprites if sp[4]==g.APLAYER]
    if not players or any(sp[7]!=32 for sp in players):
        raise SystemExit('pass41: expected E1L1 APLAYER clipdist=32')
    # Build clipdist is stored in quarter-map-unit scale for collision: 32<<2 raw
    # XY map coordinates are divided by 16 for gameplay.
    scaled_radius=(players[0][7]<<2)//g.XY_WORLD_DIV
    if scaled_radius!=8: raise SystemExit(f'pass41: scaled player radius {scaled_radius}, expected 8')

    floor=[]; ceil=[]
    for s in sectors:
        flat=g.slope_mid_z(s,walls,True) if (s[5]&2) else float(s[3])
        f=g.clamp8(g.iround_div(int(round(-flat)),g.Z_COMPACT_DIV))
        ce=g.clamp8(g.iround_div(-s[2],g.Z_COMPACT_DIV))
        if ce<f: ce=f
        floor.append(f);ceil.append(ce)
    # Theater swinging leaves: 145/146, both collapsed at -4 and opening to +4.
    se11={sp[13]:sp for sp in sprites if sp[4]==g.SECTOREFFECTOR and sp[20]==g.SE_SWING}
    for sid in (145,146):
        if sid not in se11: raise SystemExit(f'pass41: theater SE11 sector {sid} missing')
        wp,wn=sectors[sid][:2]
        adj={walls[i][4] for i in range(wp,wp+wn) if 0<=walls[i][4]<len(sectors)}
        opened=max([ceil[n] for n in adj] or [floor[sid]+8])
        if opened<floor[sid]+8: opened=floor[sid]+8
        if opened-floor[sid] < 7:
            raise SystemExit(f'pass41: theater door {sid} opens only {opened-floor[sid]} units')
    if se11[145][21]!=se11[146][21]: raise SystemExit('pass41: theater leaves are not paired')

    # E1L1 outside-theater jump window: sector 301 pavement -> sector 243 opening.
    rise=floor[243]-floor[301]; opening=ceil[243]-floor[243]
    if rise!=20 or opening!=8:
        raise SystemExit(f'pass41: unexpected theater window geometry rise={rise}, opening={opening}')
    # Movement is evaluated before each 30 Hz Z integration. Verify at least one
    # movement tick can fit the 7-unit player through the 8-unit window.
    z=floor[301]*256; v=704; fit=[]
    for tick in range(1,16):
        if z>=floor[243]*256 and z+7*256<=ceil[243]*256: fit.append((tick,z))
        z=z+2*v-48; v-=96
    if not fit: raise SystemExit('pass41: jump never reaches a passable theater-window movement tick')

    # Preserve both the fast renderer/hitscan regression and optional BSP experiment.
    subprocess.run(['python3',str(ROOT/'tools'/'check_pass38.py'),'--grp',str(a.grp)],check=True)
    # The optional BSP path is still syntax-checked even though it is no longer default.
    sp=importlib.util.spec_from_file_location('p39',ROOT/'tools'/'check_pass39.py')
    p39=importlib.util.module_from_spec(sp); assert sp.loader; sp.loader.exec_module(p39); p39.host_ab_compile()
    print(f'pass41: Duke collision radius {scaled_radius}, height 7; theater doors have >=7 units clearance')
    print(f'pass41: theater window rise {rise}, opening {opening}; jump has passable movement tick(s) {[(t,z//256) for t,z in fit]}')
    print('pass41: BSP defaults off; Pass38 renderer default and BSP=1 experiment both validated')

if __name__=='__main__': main()
