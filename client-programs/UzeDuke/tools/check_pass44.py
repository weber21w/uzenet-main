#!/usr/bin/env python3
"""Pass 44: simple lotag-17 elevators, automatic crouch, passable vent, removed stall doors."""
from __future__ import annotations
import argparse, importlib.util, re, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; HDR=ROOT/'maps'/'build_map_e1l1.h'; GEN=ROOT/'tools'/'gen_build_map.py'

def load(path,name):
    sp=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(sp);assert sp.loader;sp.loader.exec_module(m);return m

def macro(text,name):
    m=re.search(rf'^#define\s+{re.escape(name)}\s+(\d+)u?\s*$',text,re.M)
    if not m: raise SystemExit(f'pass44: missing macro {name}')
    return int(m.group(1))

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--grp',type=Path,required=True);a=ap.parse_args()
    c=SRC.read_text();h=HDR.read_text();g=load(GEN,'gbm44')
    for n in ('#define DOOM_PLAYER_CROUCH_HEIGHT_PS 4','BUILD_LIFT_USE_COUNT','build_lift_role_for_sector',
              'Automatic Duke crouch','Standing on an elevator: USE always toggles it'):
        if n not in c and n not in h: raise SystemExit(f'pass44: missing {n!r}')
    if macro(h,'DOOM_LIFT_COUNT')!=2 or macro(h,'BUILD_LIFT_USE_COUNT')!=2:
        raise SystemExit('pass44: expected two lotag-17 elevators')
    if macro(h,'BUILD_SIMPLE_DOOR_COUNT')!=5 or macro(h,'BUILD_DOOR_USE_COUNT')!=9:
        raise SystemExit('pass44: bathroom stall door removal did not reduce SE11 groups/uses')
    for n in ('{55u,12,-4,0u}','{302u,16,-4,4u}','{1152,-3088,0u}','{1176,-2668,1u}'):
        if n not in h: raise SystemExit(f'pass44: expected elevator record {n}')
    m=re.search(r'static const BuildSector build_sectors\[BUILD_SECTOR_COUNT\] PROGMEM = \{\n(.*?)\n\};',h,re.S)
    if not m: raise SystemExit('pass44: cannot parse Build sector table')
    rec=[]
    for a0,a1,a2,a3 in re.findall(r'\{(\d+)u,(\d+)u,(\d+)u,(\d+)u\}',m.group(1)):
        p=int(a0)|(int(a1)<<8)|(int(a2)<<16)|(int(a3)<<24); rec.append(((p>>16)&255,(p>>24)&255))
    def s8(v): return v-256 if v&128 else v
    if tuple(map(s8,rec[79]))!=tuple(map(s8,rec[313])) or tuple(map(s8,rec[80]))!=tuple(map(s8,rec[313])):
        raise SystemExit(f'pass44: stall sectors not flattened to bathroom: 79={rec[79]} 80={rec[80]} 313={rec[313]}')

    raw=g.extract_grp(a.grp,'E1L1.MAP');start,sectors,walls,sprites=g.parse_map(raw)
    lifts=[i for i,s in enumerate(sectors) if s[20]==17]
    if lifts!=[55,302]: raise SystemExit(f'pass44: unexpected lotag17 sectors {lifts}')
    stalls=[sp for sp in sprites if sp[4]==g.SECTOREFFECTOR and sp[20]==g.SE_SWING and sp[21] in (193,194)]
    if {sp[13] for sp in stalls}!={79,80}: raise SystemExit('pass44: expected bathroom stalls at sectors79/80')

    # Reconstruct the compact topology and verify the masked tile-560 bathroom
    # vent remains a portal rather than being converted to the solid sentinel.
    xs=[w[0] for w in walls];ys=[-w[1] for w in walls]
    crx=(min(xs)+max(xs))//2;cry=(min(ys)+max(ys))//2
    cwx=g.iround_div(crx,g.XY_WORLD_DIV);cwy=g.iround_div(cry,g.XY_WORLD_DIV)
    pcx=cwx*g.XY_WORLD_DIV;pcy=cwy*g.XY_WORLD_DIV
    xy=[(g.iround_div(w[0]-pcx,g.XY_COMPACT_DIV),g.iround_div((-w[1])-pcy,g.XY_COMPACT_DIV)) for w in walls]
    simp,ranges,_,_=g.simplify_compact_walls(sectors,walls,xy)
    first,count=ranges[77]
    if not any(simp[i][2]==78 for i in range(first,first+count)):
        raise SystemExit('pass44: bathroom vent 77->78 is still solid')

    with tempfile.TemporaryDirectory(prefix='uzeduke-p44-') as td:
        out=Path(td)/'build_map_e1l1.h'
        cp=subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.PIPE,text=True)
        if out.read_bytes()!=HDR.read_bytes(): raise SystemExit('pass44: deterministic header regeneration differs')
        for line in ('Removed E1L1 bathroom stall swing groups: [193, 194]','Lotag-17 simple elevators: 2'):
            if line not in cp.stdout: raise SystemExit(f'pass44: generator summary missing {line!r}')

    p29=load(ROOT/'tools'/'check_pass29.py','p29compile44');p29.host_compile()
    print('pass44: lotag17 elevators 55(-4<->12) and 302(-4<->16) generated and runtime-wired')
    print('pass44: bathroom SE11 hitags193/194 removed; masked tile560 vent portal is passable')
    print('pass44: automatic 4-unit low-clearance crouch + 5-unit airborne tuck compiled')
    print('pass44: deterministic regeneration and strict host compile matrix passed')

if __name__=='__main__': main()
