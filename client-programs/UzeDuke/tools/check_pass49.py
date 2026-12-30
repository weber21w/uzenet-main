#!/usr/bin/env python3
"""Pass 49: perspective-scaled VIEWSCREEN panels and compact interaction SFX."""
from __future__ import annotations
import argparse, importlib.util, re, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; HDR=ROOT/'maps'/'build_map_e1l1.h'; GEN=ROOT/'tools'/'gen_build_map.py'
SND=ROOT/'UzeDukeSounds.c'; SNDH=ROOT/'UzeDukeSounds.h'

def load(path,name):
    sp=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(sp);assert sp.loader;sp.loader.exec_module(m);return m

def macro(text,name):
    m=re.search(rf'^#define\s+{re.escape(name)}\s+(\d+)u?\s*$',text,re.M)
    if not m: raise SystemExit(f'pass49: missing macro {name}')
    return int(m.group(1))

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--grp',type=Path,required=True);a=ap.parse_args()
    c=SRC.read_text();h=HDR.read_text();gtext=GEN.read_text();snd=SND.read_text();sndh=SNDH.read_text()
    if macro(h,'BUILD_VIEWSCREEN_COUNT')!=5 or macro(h,'BUILD_SECURITY_CAMERA_COUNT')!=7:
        raise SystemExit('pass49: expected E1L1 5 viewscreens / 7 cameras')
    if macro(h,'BUILD_SWITCH_COUNT')!=4:
        raise SystemExit('pass49: lighting switches should remain omitted')
    for token in ('uint8_t angle; } BuildViewscreen','build_render_viewscreen','*REC'):
        if token not in h+c: raise SystemExit(f'pass49: missing {token!r}')
    if 'fixed 9x9 screen-space square' in c:
        raise SystemExit('pass49: stale fixed-screen-space monitor renderer remains')
    for token in ('DOOM_SFX_UI','DOOM_SFX_JET','DOOM_SFX_DRY'):
        if token not in sndh or token not in c: raise SystemExit(f'pass49: missing {token}')
    for token in ('sfx_ui[]','sfx_jet[]','sfx_dry[]'):
        if token not in snd: raise SystemExit(f'pass49: missing sound stream {token}')

    g=load(GEN,'gbm49');raw=g.extract_grp(a.grp,'E1L1.MAP');_start,sectors,walls,sprites=g.parse_map(raw)
    vs=[sp for sp in sprites if sp[4]==502]
    if len(vs)!=5 or not all(sp[3]&16 for sp in vs):
        raise SystemExit('pass49: expected five wall-aligned VIEWSCREEN sprites')
    # Generator must retain reflected wall-normal angle for perspective panel orientation.
    expected=[(-(sp[15]//8))&255 for sp in vs]
    hm=re.search(r'static const BuildViewscreen build_viewscreens.*?= \{(.*?)\n\};',h,re.S)
    got=[int(x) for x in re.findall(r'\{[-\d]+,[-\d]+,\d+u,[-\d]+,(\d+)u\}',hm.group(1))]
    if got!=expected: raise SystemExit(f'pass49: viewscreen angles differ: {got} != {expected}')
    with tempfile.TemporaryDirectory(prefix='uzeduke-p49-') as td:
        out=Path(td)/'build_map_e1l1.h'
        subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.PIPE,text=True)
        if out.read_bytes()!=HDR.read_bytes(): raise SystemExit('pass49: deterministic header regeneration differs')
    p48=load(ROOT/'tools'/'check_pass48.py','p48for49')
    # Strict host matrix includes UzeDukeSounds.c.
    p29=load(ROOT/'tools'/'check_pass29.py','p29for49');p29.host_compile()
    print('pass49: 5 VIEWSCREENs retain wall orientation and render as perspective-scaled world panels')
    print('pass49: lighting-only switches remain omitted; cameras themselves remain non-rendered')
    print('pass49: camera/UI, jetpack and dry-fire procedural SFX compiled in')
    print('pass49: deterministic E1L1 regeneration and strict host compile matrix passed')
if __name__=='__main__': main()
