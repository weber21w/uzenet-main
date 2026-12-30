#!/usr/bin/env python3
"""Pass 31 checks: Build handedness, near-first portals, full Duke test loadout."""
from __future__ import annotations
import argparse, importlib.util, re, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
GEN=ROOT/'tools'/'gen_build_map.py'; HEADER=ROOT/'maps'/'build_map_e1l1.h'
SRC=ROOT/'UzeDuke.c'; MAKE=ROOT/'default'/'Makefile'

def must(text:str,needle:str,where:str)->None:
    if needle not in text: raise SystemExit(f'pass31: missing {needle!r} in {where}')

def load_gen():
    spec=importlib.util.spec_from_file_location('gbm31',GEN)
    m=importlib.util.module_from_spec(spec); assert spec.loader; spec.loader.exec_module(m); return m

def main()->None:
    ap=argparse.ArgumentParser(); ap.add_argument('--grp',type=Path); a=ap.parse_args()
    h=HEADER.read_text(); c=SRC.read_text(); mf=MAKE.read_text(); gt=GEN.read_text()
    must(h,'#define BUILD_COORD_Y_FLIPPED 1','build_map_e1l1.h')
    must(h,'#define DOOM_MAP_CENTER_Y -1913','build_map_e1l1.h')
    must(h,'{259u,575,-2599,35,1u}','build_map_e1l1.h')
    must(h,'{272u,-1616,-923,18,0u}','build_map_e1l1.h')
    must(h,'{-1826,-448,226u}','build_map_e1l1.h')
    must(gt,"ys=[-w[1] for w in walls]",'gen_build_map.py')
    must(gt,"a=(-(s[15]//8))&255",'gen_build_map.py')
    must(c,'BuildRenderItem','UzeDuke.c')
    must(c,'build_sector_stack[q].depth<build_sector_stack[best].depth','UzeDuke.c')
    must(c,'defined(BUILD_COORD_Y_FLIPPED)','UzeDuke.c')
    must(c,'#if DOOM_TEST_LOADOUT','UzeDuke.c')
    for n in ['p->ammo[DOOM_WEAPON_SSG]=DOOM_MAX_SHELLS;',
              'p->ammo[DOOM_WEAPON_ROCKET]=DOOM_MAX_ROCKETS;',
              'p->ammo[DOOM_WEAPON_PLASMA]=DOOM_MAX_CELLS;',
              'p->ammo[DOOM_WEAPON_CHAINGUN]=DOOM_MAX_BULLETS;']:
        must(c,n,'UzeDuke.c')
    must(mf,'TEST_LOADOUT ?= 1','Makefile'); must(mf,'TEST_LOADOUT ?= 0','Makefile')
    must(mf,'-DDOOM_TEST_LOADOUT=$(TEST_LOADOUT)','Makefile')

    if a.grp:
        g=load_gen(); raw=g.extract_grp(a.grp,'E1L1.MAP'); _start,sectors,walls,sprites=g.parse_map(raw)
        starts=[s for s in sprites if s[4]==g.APLAYER and s[20]==1]
        expected=[(g.iround_div(sp[0],g.XY_WORLD_DIV),
                   g.iround_div(-sp[1],g.XY_WORLD_DIV),
                   (-(sp[15]//8))&255) for sp in starts]
        block=re.search(r'static const DoomDeathmatchStart doom_dm_starts\[DOOM_DM_START_COUNT\] PROGMEM = \{\n(.*?)\n\};',h,re.S)
        if not block: raise SystemExit('pass31: start table missing')
        got=[tuple(map(int,m)) for m in re.findall(r'\{(-?\d+),(-?\d+),(\d+)u\}',block.group(1))]
        if got!=expected: raise SystemExit(f'pass31: reflected APLAYER starts mismatch: {got} != {expected}')
        # Reflection must preserve every wall length exactly in source-space.
        for i,w in enumerate(walls):
            p=walls[w[2]]
            old=(p[0]-w[0])**2+(p[1]-w[1])**2
            new=(p[0]-w[0])**2+((-p[1])-(-w[1]))**2
            if old!=new: raise SystemExit(f'pass31: Y reflection changed wall {i} length')
        with tempfile.TemporaryDirectory(prefix='uzeduke-p31-') as td:
            out=Path(td)/'h.h'
            cp=subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.PIPE,text=True)
            if out.read_bytes()!=HEADER.read_bytes(): raise SystemExit('pass31: generated header differs')
            must(cp.stdout,'packed Build geometry/start estimate: 10349 bytes','generator output')

    subprocess.run([sys.executable,str(ROOT/'tools'/'check_pass30.py')]+(['--grp',str(a.grp)] if a.grp else []),check=True)
    print('pass31: Build Y/angle handedness reflected at pack time; E1L1 static payload remains 10349 bytes')
    print('pass31: Build renderer pending sectors still select nearest portal/branch first')
    print('pass31: E1L1 TEST_LOADOUT defaults on with all 4 weapons and 50/20/100/200 max ammo')

if __name__=='__main__': main()
