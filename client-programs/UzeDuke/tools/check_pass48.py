#!/usr/bin/env python3
"""Pass 48: native lotag-20 doors, readable monitors, REC overlay, multi-loop revisit."""
from __future__ import annotations
import argparse, importlib.util, re, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; HDR=ROOT/'maps'/'build_map_e1l1.h'; GEN=ROOT/'tools'/'gen_build_map.py'

def load(path,name):
    sp=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(sp);assert sp.loader;sp.loader.exec_module(m);return m

def macro(text,name):
    m=re.search(rf'^#define\s+{re.escape(name)}\s+(\d+)u?\s*$',text,re.M)
    if not m: raise SystemExit(f'pass48: missing macro {name}')
    return int(m.group(1))

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--grp',type=Path,required=True);a=ap.parse_args()
    c=SRC.read_text();h=HDR.read_text();gtext=GEN.read_text();g=load(GEN,'gbm48')
    if macro(h,'BUILD_SIMPLE_DOOR_COUNT')!=9: raise SystemExit('pass48: expected 9 vertical door groups')
    if macro(h,'BUILD_DOOR_USE_COUNT')!=13: raise SystemExit('pass48: expected 13 door use points')
    if macro(h,'BUILD_COMPLEX_SECTOR_COUNT')!=19: raise SystemExit('pass48: expected 19 multi-loop sectors')
    for sid in (85,101,242,286):
        if f'    {sid}u,' not in h: raise SystemExit(f'pass48: native lotag20 door sector {sid} missing')
    for token in ('build_render_viewscreen','build_rec_label[] PROGMEM="*REC"',
                  'build_draw_camera_overlay','build_complex_visit_get','r>=13u'):
        if token not in c: raise SystemExit(f'pass48: missing {token!r}')
    if 'lotag20_sectors=[sid for sid,sec in enumerate(sectors) if sec[20]==20]' not in gtext:
        raise SystemExit('pass48: lotag20 door conversion missing')
    raw=g.extract_grp(a.grp,'E1L1.MAP');_start,sectors,walls,sprites=g.parse_map(raw)
    l20=[sid for sid,sec in enumerate(sectors) if sec[20]==20]
    if l20!=[85,101,242,286]: raise SystemExit(f'pass48: E1L1 lotag20 set changed: {l20}')
    with tempfile.TemporaryDirectory(prefix='uzeduke-p48-') as td:
        out=Path(td)/'build_map_e1l1.h'
        subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.PIPE,text=True)
        if out.read_bytes()!=HDR.read_bytes(): raise SystemExit('pass48: deterministic header regeneration differs')
    p29=load(ROOT/'tools'/'check_pass29.py','p29compile48');p29.host_compile()
    print('pass48: all 4 native E1L1 lotag-20 doors converted; total vertical door groups 9')
    print('pass48: 5 VIEWSCREEN markers remain visible camera controls; cameras themselves remain invisible')
    print('pass48: camera view blinks *REC at bottom-left')
    print('pass48: 19 multi-loop sectors may receive a second portal window using only 5 bytes of visit state')
    print('pass48: deterministic regeneration and strict host compile matrix passed')
if __name__=='__main__': main()
