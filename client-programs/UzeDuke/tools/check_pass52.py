#!/usr/bin/env python3
from pathlib import Path
import argparse, importlib.util, re, subprocess, tempfile
ROOT=Path(__file__).resolve().parents[1]

def load(path,name):
    sp=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(sp);assert sp.loader;sp.loader.exec_module(m);return m

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--grp',type=Path,required=True);a=ap.parse_args()
    c=(ROOT/'UzeDuke.c').read_text();h=(ROOT/'maps/build_map_e1l1.h').read_text()
    for needle,label in [
        ('static uint8_t build_inner_overlap_order(uint16_t first,uint8_t wa,uint8_t wb)','inner-loop projected overlap comparator'),
        ('if(hi-lo<1) return 0u;','two-pixel overlap threshold'),
        ('if(av>bv+1) return 1u;','inverse-depth near comparison'),
        ('if(bv>av+1) return 2u;','inverse-depth far comparison'),
        ('const uint8_t exact=build_inner_overlap_order(first,i,cur);','same-bin insertion-sort refinement'),
        ('build_wall_is_inner((uint16_t)(first+i)) &&','candidate restricted to inner loops'),
        ('build_wall_is_inner((uint16_t)(first+cur))','existing wall restricted to inner loops')]:
        if needle not in c: raise SystemExit(f'pass52 missing: {label}')
    m=re.search(r'#define BUILD_INNER_WALL_COUNT (\d+)u',h)
    if not m or int(m.group(1))<=0: raise SystemExit('pass52: no inner-loop hints generated')
    # No new persistent arrays should be introduced for the refinement.
    if 'build_inner_overlap_cache[' in c or 'build_inner_depth_cache[' in c:
        raise SystemExit('pass52: unexpected persistent overlap/depth cache')
    with tempfile.TemporaryDirectory() as td:
        out=Path(td)/'map.h'
        subprocess.run(['python3',str(ROOT/'tools/gen_build_map.py'),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.DEVNULL)
        if out.read_bytes()!=(ROOT/'maps/build_map_e1l1.h').read_bytes():
            raise SystemExit('pass52: generated E1L1 header is not deterministic')
    p29=load(ROOT/'tools/check_pass29.py','p29compile52');p29.host_compile()
    print(f'pass52: projected overlap/inverse-depth refinement active for {m.group(1)} inner-loop walls only')
    print('pass52: no persistent ordering cache added; deterministic regeneration + strict host matrix passed')
if __name__=='__main__': main()
