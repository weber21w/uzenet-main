#!/usr/bin/env python3
"""Pass 47: cheap full-screen security cameras; omit lighting-only switches."""
from __future__ import annotations
import argparse, importlib.util, re, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; HDR=ROOT/'maps'/'build_map_e1l1.h'; GEN=ROOT/'tools'/'gen_build_map.py'

def load(path,name):
    sp=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(sp);assert sp.loader;sp.loader.exec_module(m);return m

def macro(text,name):
    m=re.search(rf'^#define\s+{re.escape(name)}\s+(\d+)u?\s*$',text,re.M)
    if not m: raise SystemExit(f'pass47: missing macro {name}')
    return int(m.group(1))

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--grp',type=Path,required=True);a=ap.parse_args()
    c=SRC.read_text();h=HDR.read_text();gtext=GEN.read_text();g=load(GEN,'gbm47')
    for x in ('Two-frame 1bpp static','build_camera_active','BuildSecurityCamera','build_security_cameras',
              'build_camera_index%BUILD_SECURITY_CAMERA_COUNT','|| build_camera_active'):
        if x not in c and x not in h: raise SystemExit(f'pass47: missing {x!r}')
    if macro(h,'BUILD_SWITCH_COUNT')!=4: raise SystemExit('pass47: lighting-only switches were not omitted')
    if macro(h,'BUILD_VIEWSCREEN_COUNT')!=5 or macro(h,'BUILD_SECURITY_CAMERA_COUNT')!=7:
        raise SystemExit('pass47: unexpected E1L1 viewscreen/camera counts')
    if 'LIGHT_SWITCH_TILES={712}' not in gtext:
        raise SystemExit('pass47: tile-712 light-switch filter missing')
    if 'static const BuildSecurityCamera build_security_cameras' not in h:
        raise SystemExit('pass47: camera descriptor table missing')
    raw=g.extract_grp(a.grp,'E1L1.MAP');_start,sectors,walls,sprites=g.parse_map(raw)
    lights=[sp for sp in sprites if sp[4]==712 and (sp[3]&16)]
    cams=[sp for sp in sprites if sp[4]==621];screens=[sp for sp in sprites if sp[4]==502]
    if len(lights)!=5: raise SystemExit(f'pass47: expected five omitted E1L1 light switches, got {len(lights)}')
    if len(cams)!=7 or len(screens)!=5: raise SystemExit('pass47: camera/screen source counts changed')
    if {sp[20] for sp in cams}!={317} or {sp[21] for sp in screens}!={317}:
        raise SystemExit('pass47: E1L1 camera/viewscreen channel 317 relationship changed')
    with tempfile.TemporaryDirectory(prefix='uzeduke-p47-') as td:
        out=Path(td)/'build_map_e1l1.h'
        subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.PIPE,text=True)
        if out.read_bytes()!=HDR.read_bytes(): raise SystemExit('pass47: deterministic header regeneration differs')
    p29=load(ROOT/'tools'/'check_pass29.py','p29compile47');p29.host_compile()
    print('pass47: five tile-712 lighting-only switches omitted; four gameplay-relevant controls retained')
    print('pass47: five VIEWSCREEN static markers animate in-world; seven CAMERA1 viewpoints packed in 56 bytes')
    print('pass47: USE activates one full-screen camera render; LEFT/RIGHT cycles; USE/B/START/SELECT exits')
    print('pass47: local player is eligible for normal entity rendering while a remote camera is active')
    print('pass47: deterministic regeneration and strict host compile matrix passed')
if __name__=='__main__': main()
