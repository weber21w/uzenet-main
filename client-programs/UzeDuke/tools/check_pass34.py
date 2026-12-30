#!/usr/bin/env python3
"""Pass 34 validation: conservative Build portals, one-way SE7, reliable vertical doors."""
from __future__ import annotations
import argparse, importlib.util, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; HDR=ROOT/'maps'/'build_map_e1l1.h'; GEN=ROOT/'tools'/'gen_build_map.py'

def must(text, needle, where):
    if needle not in text:
        raise SystemExit(f'pass34: missing {needle!r} in {where}')

def load_gen():
    spec=importlib.util.spec_from_file_location('gbm34',GEN)
    m=importlib.util.module_from_spec(spec); assert spec.loader; spec.loader.exec_module(m); return m

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--grp',type=Path,required=True); a=ap.parse_args()
    c=SRC.read_text(); h=HDR.read_text(); gt=GEN.read_text()

    # Renderer completeness-first path: sibling walls always restart from the
    # incoming branch aperture, and we use the spare 2-bit visit state (3).
    must(c,'build_clip_from_item(&item);\n                build_wall_sector_hint=ss;\n                doom_render_seg(wall);','UzeDuke.c')
    must(c,'build_sector_visit_count(in->sector)>=3u','UzeDuke.c')
    if 'build_sort_sector_walls' in c or 'build_wall_order[' in c:
        raise SystemExit('pass34: old per-sector midpoint wall ordering still present')

    # Player sector state must be independent from global query hints.
    must(c,'build_find_sector_xy_hint','UzeDuke.c')
    must(c,'player_ss[slot]=newss;','UzeDuke.c')
    must(c,'const uint16_t start=(player_ss[local_slot]<BUILD_SECTOR_COUNT)?player_ss[local_slot]','UzeDuke.c')

    # Closed dynamic two-sided Build doors must be classified from their current
    # vertical opening, not only from the original wall cstat.
    must(c,'if(high_floor>=low_ceil) return 1u;','UzeDuke.c')
    must(c,'#define DOOM_DOOR_SPEED88 256','UzeDuke.c')
    must(h,'#define BUILD_TRANSPORT_ENTRY_MASK 2u','build_map_e1l1.h')
    must(gt,'transport_entry_mask','gen_build_map.py')
    must(c,'if(!(BUILD_TRANSPORT_ENTRY_MASK & ((uint16_t)1u<<i))) continue;','UzeDuke.c')
    must(c,'if(p->vz88>=0 || !(old_z88>=plane && new_z88<plane)) continue;','UzeDuke.c')

    g=load_gen(); raw=g.extract_grp(a.grp,'E1L1.MAP'); start,sectors,walls,sprites=g.parse_map(raw)
    # Verify the one-way choice is not a magic-number accident: source sector272
    # is portal-connected to the header start, destination259 is in the main map
    # disconnected component until the transport occurs.
    adj=[set() for _ in sectors]
    for sid,sec in enumerate(sectors):
        for wi in range(sec[0],sec[0]+sec[1]):
            nb=walls[wi][4]
            if 0<=nb<len(sectors): adj[sid].add(nb)
    inf=10**6; dist=[inf]*len(sectors); dist[start[4]]=0; q=[start[4]]
    for sid in q:
        for nb in adj[sid]:
            if dist[nb]>dist[sid]+1:
                dist[nb]=dist[sid]+1; q.append(nb)
    if not (dist[272] < inf and dist[259] == inf):
        raise SystemExit(f'pass34: unexpected transport component distances 272={dist[272]} 259={dist[259]}')

    se7=[sp for sp in sprites if sp[4]==g.SECTOREFFECTOR and sp[20]==g.SE_TRANSPORT and sp[21]==252]
    if sorted(sp[13] for sp in se7)!=[259,272]:
        raise SystemExit(f'pass34: E1L1 SE7 pair changed: {[sp[13] for sp in se7]}')
    theater=[sp for sp in sprites if sp[4]==g.SECTOREFFECTOR and sp[20]==g.SE_SWING and sp[21]==221]
    if sorted(sp[13] for sp in theater)!=[145,146]:
        raise SystemExit(f'pass34: theater SE11 pair changed: {[sp[13] for sp in theater]}')

    # Generator must remain deterministic from the user's GRP.
    with tempfile.TemporaryDirectory(prefix='uzeduke-p34-') as td:
        out=Path(td)/'build_map_e1l1.h'
        cp=subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP',
                           '--display-name','E1L1','--output',str(out)],check=True,
                           stdout=subprocess.PIPE,text=True)
        if out.read_bytes()!=HDR.read_bytes():
            raise SystemExit('pass34: generated E1L1 header differs')
        must(cp.stdout,'SE 7 one-way entry mask: 0x2','generator output')
        must(cp.stdout,'packed Build geometry/start estimate: 10481 bytes','generator output')

    # Current strict host syntax coverage (Duke bots off/on + six Doom targets).
    subprocess.run([sys.executable,str(ROOT/'tools'/'check_pass29.py')],check=True)
    print('pass34: conservative per-wall Build portal clipping validated')
    print('pass34: tracked player-sector state + one-way E1L1 SE7 272 -> 259 validated')
    print('pass34: theater SE11 sectors145/146 use dynamic vertical closure and faster opening')
    print('pass34: static E1L1 payload remains 10481 bytes')

if __name__=='__main__': main()
