#!/usr/bin/env python3
from pathlib import Path
import argparse, importlib.util, re, subprocess, tempfile
ROOT=Path(__file__).resolve().parents[1]

def load(path,name):
    sp=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(sp);assert sp.loader;sp.loader.exec_module(m);return m

def macro(text,name):
    m=re.search(rf'^#define\s+{re.escape(name)}\s+(\d+)u?\s*$',text,re.M)
    if not m: raise SystemExit(f'pass53: missing {name}')
    return int(m.group(1))

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--grp',type=Path,required=True);a=ap.parse_args()
    c=(ROOT/'UzeDuke.c').read_text();h=(ROOT/'maps/build_map_e1l1.h').read_text()
    required=[
      ('#define BUILD_DEPTH_INNER 0x40u','inner flag cached in depth link'),
      ('pgm_read_byte(&build_sectors[back].b2)','direct back floor load'),
      ('pgm_read_byte(&build_sectors[back].b3)','direct back ceiling load'),
      ('const uint8_t back_mover=build_mover_role_for_sector(back);','single back mover lookup'),
      ('if(!complex) return 0u;','single-loop point2 fast path'),
      ('puff_ss[i]=doom_find_subsector_xy(x,y);','spawn-time puff sector assignment'),
      ('if(!puffs[i].ttl){puffs[i].active=0u;puff_ss[i]=0xffffu;}','expired puff sector clear'),
      ('build_inner_runs','range-compressed inner-loop hints')]
    for needle,label in required:
        if needle not in c and needle not in h: raise SystemExit(f'pass53 missing: {label}')
    if 'build_inner_wall[' in h or 'build_wall_is_inner(' in c:
        raise SystemExit('pass53: old per-wall inner bitset path still present')
    walls=macro(h,'BUILD_WALL_COUNT'); inner=macro(h,'BUILD_INNER_WALL_COUNT'); runs=macro(h,'BUILD_INNER_RUN_COUNT')
    m=re.search(r'static const BuildInnerRun build_inner_runs.*?= \{(.*?)\n\};',h,re.S)
    if not m: raise SystemExit('pass53: no inner run table')
    parsed=[tuple(map(int,x)) for x in re.findall(r'\{(\d+)u,(\d+)u\}',m.group(1))]
    if len(parsed)!=runs or sum(n for _,n in parsed)!=inner:
        raise SystemExit('pass53: inner run coverage mismatch')
    old_bytes=(walls+7)//8
    new_bytes=runs*3
    if new_bytes>=old_bytes:
        raise SystemExit('pass53: inner range representation did not shrink')
    # Deterministic regeneration.
    with tempfile.TemporaryDirectory() as td:
        out=Path(td)/'map.h'
        subprocess.run(['python3',str(ROOT/'tools/gen_build_map.py'),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.DEVNULL)
        if out.read_bytes()!=(ROOT/'maps/build_map_e1l1.h').read_bytes():
            raise SystemExit('pass53: generated E1L1 header is not deterministic')
    p29=load(ROOT/'tools/check_pass29.py','p29compile53');p29.host_compile()
    print(f'pass53: inner hints {old_bytes} byte bitset -> {new_bytes} byte runs; run offsets folded into complex-sector words')
    print('pass53: puff sectors cached at spawn; direct back-height/single-mover hot path active')
    print('pass53: deterministic regeneration + strict host compile matrix passed')
if __name__=='__main__': main()
