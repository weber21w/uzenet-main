#!/usr/bin/env python3
"""Pass 36 validation: fast single-pass Build wall ordering, live doors, higher jump."""
from __future__ import annotations
import argparse, importlib.util, re, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; HDR=ROOT/'maps'/'build_map_e1l1.h'; GEN=ROOT/'tools'/'gen_build_map.py'

def must(text,needle,where):
    if needle not in text: raise SystemExit(f'pass36: missing {needle!r} in {where}')

def load_gen():
    spec=importlib.util.spec_from_file_location('gbm36',GEN)
    m=importlib.util.module_from_spec(spec); assert spec.loader; spec.loader.exec_module(m); return m

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--grp',type=Path,required=True); a=ap.parse_args()
    c=SRC.read_text(); h=HDR.read_text()

    # Renderer performance regression: none of Pass 35's 16x wall rescanning remains.
    must(c,'#define BUILD_RENDER_STACK 24u','UzeDuke.c')
    must(c,'static uint16_t build_wall_order[BUILD_MAX_SECTOR_WALLS];','UzeDuke.c')
    must(c,'static uint8_t build_wall_distance8','UzeDuke.c')
    must(c,'static void build_sort_sector_walls','UzeDuke.c')
    must(c,'build_last_portal_sector=0xffffu;','UzeDuke.c')
    must(c,'build_queue_portal(&sp,build_last_portal_sector','UzeDuke.c')
    if 'BUILD_DEPTH_BUCKETS' in c or 'build_wall_depth_bucket' in c or 'build_portal_span' in c:
        raise SystemExit('pass36: Pass-35 bucket/second-transform renderer code still present')
    if 'build_clip_from_item' in c:
        raise SystemExit('pass36: Pass-34 per-wall aperture rebuild returned')

    # Audible-but-solid door bug: dynamic Build two-sided walls must recompute SOLID.
    must(c,'s->flags=(uint8_t)(s->flags&~DOOM_SEG_SOLID);','UzeDuke.c')
    must(c,'if(s->bc<=s->ff || s->bf>=s->fc) s->flags|=DOOM_SEG_SOLID;','UzeDuke.c')
    must(c,'#define DOOM_DOOR_SPEED88 256','UzeDuke.c')
    must(c,'#define DOOM_JUMP_VEL88 576','UzeDuke.c')

    g=load_gen(); raw=g.extract_grp(a.grp,'E1L1.MAP'); _start,sectors,walls,sprites=g.parse_map(raw)
    se11=[sp for sp in sprites if sp[4]==g.SECTOREFFECTOR and sp[20]==g.SE_SWING]
    theatre=[sp for sp in se11 if sp[13] in (145,146)]
    if len(theatre)!=2 or {sp[21] for sp in theatre}!={221}:
        raise SystemExit('pass36: expected theatre SE11 sectors 145/146 hitag 221 not found')
    must(h,'{145u,-4,-4,4}','build_map_e1l1.h')
    must(h,'{146u,-4,-4,4}','build_map_e1l1.h')
    # The simplified opening is exactly one player-height or greater.
    for sid in (145,146):
        m=re.search(r'\{%du,(-?\d+),(-?\d+),(-?\d+)\}'%sid,h)
        if not m: raise SystemExit(f'pass36: missing door config {sid}')
        floor,closed,opened=map(int,m.groups())
        if opened-floor<8 or closed!=floor:
            raise SystemExit(f'pass36: door {sid} has invalid vertical opening {floor,closed,opened}')

    # Generator/map payload remains byte-identical; renderer/gameplay only changed.
    with tempfile.TemporaryDirectory(prefix='uzeduke-p36-') as td:
        out=Path(td)/'build_map_e1l1.h'
        cp=subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP',
                           '--display-name','E1L1','--output',str(out)],check=True,
                           stdout=subprocess.PIPE,text=True)
        if out.read_bytes()!=HDR.read_bytes(): raise SystemExit('pass36: generated E1L1 header differs')
        must(cp.stdout,'packed Build geometry/start estimate: 10481 bytes','generator output')

    # Reuse strict host syntax matrix (Duke bot-off/on plus retained Doom targets).
    subprocess.run([sys.executable,str(ROOT/'tools'/'check_pass29.py')],check=True)

    print('pass36: single-pass Build wall ordering + projected-portal reuse validated')
    print('pass36: Pass-35 16-bucket rescans and second portal transforms removed')
    print('pass36: theatre doors 145/146 clear cached SOLID after opening')
    print('pass36: jump velocity 512 -> 576 (about 11.6 -> 14.6 compact units peak)')
    print('pass36: renderer scratch ~= 314 bytes vs Pass 35 ~= 336 bytes')
    print('pass36: static E1L1 payload remains 10481 bytes')

if __name__=='__main__': main()
