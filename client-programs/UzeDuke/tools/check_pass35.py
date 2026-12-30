#!/usr/bin/env python3
"""Pass 35 validation: global HLR + front-to-back Build continuation traversal."""
from __future__ import annotations
import argparse, importlib.util, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; HDR=ROOT/'maps'/'build_map_e1l1.h'; GEN=ROOT/'tools'/'gen_build_map.py'

def must(text, needle, where):
    if needle not in text:
        raise SystemExit(f'pass35: missing {needle!r} in {where}')

def load_gen():
    spec=importlib.util.spec_from_file_location('gbm35',GEN)
    m=importlib.util.module_from_spec(spec); assert spec.loader; spec.loader.exec_module(m); return m

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--grp',type=Path,required=True); a=ap.parse_args()
    c=SRC.read_text(); h=HDR.read_text()

    must(c,'#define BUILD_RENDER_STACK 32u','UzeDuke.c')
    must(c,'#define BUILD_DEPTH_BUCKETS 16u','UzeDuke.c')
    must(c,'static uint8_t build_wall_depth_bucket','UzeDuke.c')
    must(c,'static uint8_t build_portal_span','UzeDuke.c')
    must(c,'doom_clip_reset();\n    doom_prepare_view();','UzeDuke.c')
    must(c,'BuildRenderFrame cont=frame;','UzeDuke.c')
    must(c,'build_sector_stack[sp++]=cont;','UzeDuke.c')
    must(c,'build_sector_stack[sp++]=child;','UzeDuke.c')
    must(c,'nb!=frame.parent','UzeDuke.c')
    if 'build_clip_from_item' in c:
        raise SystemExit('pass35: Pass-34 per-wall 128-column aperture rebuild still present')
    if 'BuildRenderItem' in c:
        raise SystemExit('pass35: old branch-local BuildRenderItem still present')

    # Preserve Pass 34's gameplay simplifications.
    must(c,'#define DOOM_DOOR_SPEED88 256','UzeDuke.c')
    must(h,'#define BUILD_TRANSPORT_ENTRY_MASK 2u','build_map_e1l1.h')
    must(c,'if(!(BUILD_TRANSPORT_ENTRY_MASK & ((uint16_t)1u<<i))) continue;','UzeDuke.c')

    g=load_gen(); raw=g.extract_grp(a.grp,'E1L1.MAP'); start,sectors,walls,sprites=g.parse_map(raw)
    # Canonical nested-loop regression areas from the user's screenshots.
    crate_inner=[walls[i][4] for i in range(sectors[182][0],sectors[182][0]+sectors[182][1])]
    if crate_inner.count(261)!=4:
        raise SystemExit(f'pass35: sector182 no longer exposes crate sector261 on four edges: {crate_inner}')
    dumpster_inner=[walls[i][4] for i in range(sectors[185][0],sectors[185][0]+sectors[185][1])]
    if dumpster_inner.count(184)!=4:
        raise SystemExit(f'pass35: sector185 no longer exposes dumpster sector184 on four edges: {dumpster_inner}')

    # Generator/map payload must remain unchanged by this renderer-only pass.
    with tempfile.TemporaryDirectory(prefix='uzeduke-p35-') as td:
        out=Path(td)/'build_map_e1l1.h'
        cp=subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP',
                           '--display-name','E1L1','--output',str(out)],check=True,
                           stdout=subprocess.PIPE,text=True)
        if out.read_bytes()!=HDR.read_bytes():
            raise SystemExit('pass35: generated E1L1 header differs')
        must(cp.stdout,'packed Build geometry/start estimate: 10481 bytes','generator output')

    subprocess.run([sys.executable,str(ROOT/'tools'/'check_pass29.py')],check=True)
    print('pass35: global column HLR + 16-bucket continuation traversal validated')
    print('pass35: Pass-34 per-wall 128-column aperture rebuild removed')
    print('pass35: crate sector182->261 and dumpster sector185->184 inner loops retained')
    print('pass35: 32 x 8-byte continuation frames = 256 bytes (8 bytes less than Pass 34 stack)')
    print('pass35: static E1L1 payload remains 10481 bytes')

if __name__=='__main__': main()
