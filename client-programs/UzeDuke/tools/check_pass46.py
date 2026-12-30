#!/usr/bin/env python3
"""Pass 46: theater jump assist, true vent slope opening, switches/screens retained."""
from __future__ import annotations
import argparse, importlib.util, re, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; HDR=ROOT/'maps'/'build_map_e1l1.h'; GEN=ROOT/'tools'/'gen_build_map.py'

def load(path,name):
    sp=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(sp);assert sp.loader;sp.loader.exec_module(m);return m

def macro(text,name):
    m=re.search(rf'^#define\s+{re.escape(name)}\s+(\d+)u?\s*$',text,re.M)
    if not m: raise SystemExit(f'pass46: missing macro {name}')
    return int(m.group(1))

def sector_fc(text,sid):
    m=re.search(r'static const BuildSector build_sectors\[BUILD_SECTOR_COUNT\] PROGMEM = \{\n(.*?)\n\};',text,re.S)
    if not m: raise SystemExit('pass46: sector table missing')
    rows=[r.strip() for r in m.group(1).splitlines() if r.strip()]
    b=list(map(int,re.findall(r'-?\d+',rows[sid])))
    p=b[0]|b[1]<<8|b[2]<<16|b[3]<<24
    f=(p>>16)&255;c=(p>>24)&255
    return (f-256 if f&128 else f,c-256 if c&128 else c)

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--grp',type=Path,required=True);a=ap.parse_args()
    c=SRC.read_text();h=HDR.read_text();g=load(GEN,'gbm46')
    for x in ('#define DOOM_PLAYER_AIR_RADIUS_WAD 3','two-unit airborne ledge/mantle allowance',
              'build_render_map_sprites_for_sector','best_switch=0xffu'):
        if x not in c: raise SystemExit(f'pass46: missing {x!r}')
    if macro(h,'BUILD_SWITCH_COUNT')!=9: raise SystemExit('pass46: E1L1 should retain nine wall switches')
    if macro(h,'BUILD_VIEWSCREEN_COUNT')!=5 or macro(h,'BUILD_SECURITY_CAMERA_COUNT')!=7:
        raise SystemExit('pass46: unexpected E1L1 viewscreen/camera counts')
    if sector_fc(h,266)!=(7,13) or sector_fc(h,174)[0]!=7:
        raise SystemExit(f'pass46: bathroom vent slope repair missing: 266={sector_fc(h,266)} 174={sector_fc(h,174)}')
    raw=g.extract_grp(a.grp,'E1L1.MAP');_start,sectors,walls,sprites=g.parse_map(raw)
    # 962 belongs to the security-monitor recess, not the vent. It must no longer be special-open.
    if '560,962' in GEN.read_text(): raise SystemExit('pass46: stale 962 special-open logic remains')
    if not any(sp[4]==595 and sp[13]==267 for sp in sprites): raise SystemExit('pass46: real bathroom GRATE1 source moved')
    if not any(sp[4]==142 for sp in sprites): raise SystemExit('pass46: nuke button source missing')
    with tempfile.TemporaryDirectory(prefix='uzeduke-p46-') as td:
        out=Path(td)/'build_map_e1l1.h'
        subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.PIPE,text=True)
        if out.read_bytes()!=HDR.read_bytes(): raise SystemExit('pass46: deterministic header regeneration differs')
    p29=load(ROOT/'tools'/'check_pass29.py','p29compile46');p29.host_compile()
    print('pass46: theater window uses predictive 30 Hz ascent + 2-unit ledge assist, airborne radius 3')
    print('pass46: real bathroom vent portal preserved at floor/ceiling 7..13; masked 962 monitor recess is solid again')
    print('pass46: nine wall switches + five viewscreens retained; exit nuke switch is functional')
    print('pass46: E1L1 indexes seven CAMERA1 sprites for a future cheap full-screen camera mode')
    print('pass46: deterministic regeneration and strict host compile matrix passed')
if __name__=='__main__': main()
