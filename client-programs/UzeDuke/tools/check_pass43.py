#!/usr/bin/env python3
"""Pass 43: high-precision Build gameplay geometry, vertical SE11 doors, air tuck, island render skip."""
from __future__ import annotations
import argparse, importlib.util, re, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; HDR=ROOT/'maps'/'build_map_e1l1.h'; GEN=ROOT/'tools'/'gen_build_map.py'; MK=ROOT/'default'/'Makefile'

def load(path,name):
    sp=importlib.util.spec_from_file_location(name,path)
    m=importlib.util.module_from_spec(sp); assert sp.loader; sp.loader.exec_module(m); return m

def macro(text,name):
    m=re.search(rf'^#define\s+{re.escape(name)}\s+(\d+)u?\s*$',text,re.M)
    if not m: raise SystemExit(f'pass43: missing macro {name}')
    return int(m.group(1))

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--grp',type=Path,required=True); a=ap.parse_args()
    c=SRC.read_text(); h=HDR.read_text(); mk=MK.read_text(); g=load(GEN,'gbm43')
    needles=(
        '#define DOOM_PLAYER_AIR_HEIGHT_PS 5',
        '#define DOOM_PLAYER_RADIUS_WAD 8',
        '#define DOOM_JUMP_VEL88 704',
        'static int16_t build_sign11',
        'static void build_load_vertex_geom',
        'build_sector_terminal_island',
        'Point-location stays in full gameplay/world coordinates',
        'doom_render_entities_for_subsector(child)',
        'static uint16_t build_trace_shot_3d_t10',
    )
    for n in needles:
        if n not in c: raise SystemExit(f'pass43: missing {n!r}')
    for n in ('avr-size -C --mcu=$(MCU) $(TARGET)','leaves less than 512 bytes for AVR stack'):
        if n not in mk: raise SystemExit(f'pass43: missing Makefile size output {n!r}')
    if 'BSP ?=' in mk: raise SystemExit('pass43: retired BSP option is still exposed')
    if macro(h,'BUILD_GEOM_PRESCALE')!=4 or macro(h,'DOOM_RUNTIME_PRESCALE')!=8:
        raise SystemExit('pass43: expected gameplay/render prescales 4/8')
    if macro(h,'BUILD_WALL_COUNT')!=1857 or macro(h,'BUILD_SECTOR_COUNT')!=317:
        raise SystemExit('pass43: unexpected compact geometry counts')
    if macro(h,'BUILD_SIMPLE_DOOR_COUNT')!=7 or macro(h,'BUILD_DOOR_USE_COUNT')!=11:
        raise SystemExit('pass43: SE11 grouping count wrong')
    if macro(h,'BUILD_TERMINAL_ISLAND_COUNT')!=25:
        raise SystemExit('pass43: terminal island count wrong')
    if macro(h,'BUILD_RENDER_BSP_AVAILABLE')!=0:
        raise SystemExit('pass43: E1L1 should not advertise the slower BSP renderer')

    raw=g.extract_grp(a.grp,'E1L1.MAP'); start,sectors,walls,sprites=g.parse_map(raw)
    se11=[sp for sp in sprites if sp[4]==g.SECTOREFFECTOR and sp[20]==g.SE_SWING and sectors[sp[13]][20]==23]
    groups={}
    for sp in se11: groups.setdefault(sp[21],set()).add(sp[13])
    if len(se11)!=11 or len(groups)!=7 or groups.get(221)!={145,146}:
        raise SystemExit(f'pass43: unexpected SE11 groups {groups}')

    xs=[w[0] for w in walls];ys=[-w[1] for w in walls]
    crx=(min(xs)+max(xs))//2;cry=(min(ys)+max(ys))//2
    cwx=g.iround_div(crx,g.XY_WORLD_DIV);cwy=g.iround_div(cry,g.XY_WORLD_DIV)
    pcx=cwx*g.XY_WORLD_DIV;pcy=cwy*g.XY_WORLD_DIV
    xy=[(g.iround_div(w[0]-pcx,g.XY_COMPACT_DIV),g.iround_div((-w[1])-pcy,g.XY_COMPACT_DIV)) for w in walls]
    simp,ranges,zr,col=g.simplify_compact_walls(sectors,walls,xy)
    if (len(simp),zr,col)!=(1857,32,48):
        raise SystemExit(f'pass43: unexpected high-res simplification {(len(simp),zr,col)}')
    world=[(cwx+x*g.BUILD_GEOM_PRESCALE,cwy+y*g.BUILD_GEOM_PRESCALE,ns,end,sid) for x,y,ns,end,sid in simp]
    islands=[]
    for sid,(first,count) in enumerate(ranges):
        ns=[simp[i][2] for i in range(first,first+count)]
        if ns and g.SOLID_SECTOR not in ns and len(set(ns))==1: islands.append(sid)
    for sid in (145,146,184,261):
        if sid not in islands: raise SystemExit(f'pass43: expected terminal island {sid} missing')

    def inside(sid,px,py):
        first,count=ranges[sid]; loop_start=first; odd=False
        for wi in range(first,first+count):
            x1,y1,ns,end,_=world[wi]; j=loop_start if end else wi+1
            x2,y2,*_=world[j]
            if ((y1>py)!=(y2>py)) and px < x1+(x2-x1)*(py-y1)/(y2-y1): odd=not odd
            if end: loop_start=wi+1
        return odd
    # The thin theater sill/window sector must have an actual interior at full
    # world precision; Pass42's point quantization could erase it.
    if not inside(301,1176,-2700) or not inside(243,1167,-2700) or not inside(244,1162,-2700):
        raise SystemExit('pass43: theater window point-location chain 301->243->244 failed')

    # Airborne capsule must have multiple frames in the 8-unit opening at the
    # 20-unit sill. Once in sector244, its floor=16 lets the player land before
    # taking the ordinary +3 step into sector245.
    def floorceil(sid):
        s=sectors[sid]
        flat=g.slope_mid_z(s,walls,True) if (s[5]&2) else float(s[3])
        fl=g.clamp8(g.iround_div(int(round(-flat)),g.Z_COMPACT_DIV))
        ce=g.clamp8(g.iround_div(-s[2],g.Z_COMPACT_DIV))
        return fl,max(fl,ce)
    f301,c301=floorceil(301); f243,c243=floorceil(243); f244,c244=floorceil(244); f245,c245=floorceil(245)
    if (f243-f301,c243-f243,f244,f245-f244)!=(20,8,16,3):
        raise SystemExit('pass43: theater window/follow-up step geometry changed')
    z=f301*256;v=704; fits=[]
    for tick in range(12):
        if z>=f243*256 and z+5*256<=c243*256: fits.append(tick)
        z=z+2*v-48;v-=96
    if len(fits)<2: raise SystemExit(f'pass43: airborne window timing too narrow {fits}')

    with tempfile.TemporaryDirectory(prefix='uzeduke-p43-') as td:
        out=Path(td)/'build_map_e1l1.h'
        cp=subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.PIPE,text=True)
        if out.read_bytes()!=HDR.read_bytes(): raise SystemExit('pass43: deterministic header regeneration differs')
        for line in ('1937 source walls -> 1857 compact walls','11 leaves in 7 groups','terminal island sectors (redundant render traversal): 25'):
            if line not in cp.stdout: raise SystemExit(f'pass43: generator summary missing {line!r}')

    # Reuse the old strict host compiler matrix only; older semantic count tests
    # intentionally describe earlier pack formats and must not be chained here.
    p29=load(ROOT/'tools'/'check_pass29.py','p29compile43'); p29.host_compile()
    print('pass43: X11/Y11 gameplay geometry validated at 4-world-unit precision; renderer remains 8-unit')
    print('pass43: all 11 SE11 swing leaves collapse to 7 shared vertical-door groups; theater 145/146 paired')
    print('pass43: terminal island traversal skipped for crate 261, dumpster center 184, and swing leaves')
    print(f'pass43: theater window full-precision sector chain works; airborne fit ticks={fits}, then floor16 -> +3 step')
    print('pass43: normal avr-size Program/Data output retained; strict host compile matrix passed')

if __name__=='__main__': main()
