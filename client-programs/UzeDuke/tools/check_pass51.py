#!/usr/bin/env python3
from pathlib import Path
import argparse, importlib.util, re, subprocess, tempfile
ROOT=Path(__file__).resolve().parents[1]

def load(path,name):
    sp=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(sp);assert sp.loader;sp.loader.exec_module(m);return m

def parse_inner_bits(text):
    m=re.search(r'static const uint8_t build_inner_wall\[[^\]]+\] PROGMEM = \{(.*?)\n\};',text,re.S)
    if not m: raise SystemExit('pass51: missing build_inner_wall table')
    return [int(x) for x in re.findall(r'(\d+)u',m.group(1))]

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--grp',type=Path,required=True);a=ap.parse_args()
    c=(ROOT/'UzeDuke.c').read_text();h=(ROOT/'maps/build_map_e1l1.h').read_text()
    for needle,label in [
        ('build_wall_is_inner','inner-loop PROGMEM hint reader'),
        ('build_prepare_sector_view(uint16_t first,uint8_t count,uint8_t loop_aware)','loop-aware hot path'),
        ('d=(int16_t)(((int32_t)avy+bvy)>>1)','inner-loop midpoint depth'),
        ('facing>0 || d2<=2304L','close-range door USE fallback')]:
        if needle not in c: raise SystemExit(f'pass51 missing: {label}')
    m=re.search(r'#define BUILD_INNER_WALL_COUNT (\d+)u',h)
    if not m or int(m.group(1))<=0: raise SystemExit('pass51: no inner walls generated')
    bits=parse_inner_bits(h)
    # E1L1 simplified inner loops: crate parent sector 182 = walls 913..916;
    # dumpster parent sector 185 = walls 935..938. These are the two hardware
    # trouble cases that motivated the midpoint ordering hint.
    for wi in list(range(913,917))+list(range(935,939)):
        if not (bits[wi>>3]&(1<<(wi&7))):
            raise SystemExit(f'pass51: expected trouble-case inner wall {wi} not marked')
    # Deterministic regeneration with the user's GRP.
    with tempfile.TemporaryDirectory() as td:
        out=Path(td)/'map.h'
        subprocess.run(['python3',str(ROOT/'tools/gen_build_map.py'),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.DEVNULL)
        if out.read_bytes()!=(ROOT/'maps/build_map_e1l1.h').read_bytes():
            raise SystemExit('pass51: generated E1L1 header is not deterministic')
    p29=load(ROOT/'tools/check_pass29.py','p29compile51');p29.host_compile()
    print(f'pass51: {m.group(1)} inner-loop walls use midpoint ordering; crate/dumpster hints verified')
    print('pass51: close-range Build door USE fallback present; deterministic regeneration + strict host matrix passed')
if __name__=='__main__': main()
