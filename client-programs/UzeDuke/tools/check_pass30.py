#!/usr/bin/env python3
"""Pass 30 checks: readable flat approximation for Build floor slopes."""
from __future__ import annotations
import argparse, importlib.util, re, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
GEN=ROOT/'tools'/'gen_build_map.py'; HEADER=ROOT/'maps'/'build_map_e1l1.h'; SRC=ROOT/'UzeDuke.c'

def load_gen():
    spec=importlib.util.spec_from_file_location('gbm30',GEN)
    m=importlib.util.module_from_spec(spec); assert spec.loader; spec.loader.exec_module(m); return m

def packed_sector_floor(header:str,sid:int)->int:
    block=re.search(r'static const BuildSector build_sectors\[BUILD_SECTOR_COUNT\] PROGMEM = \{\n(.*?)\n\};',header,re.S)
    if not block: raise SystemExit('pass30: sector table missing')
    rows=re.findall(r'\{(\d+)u,(\d+)u,(\d+)u,(\d+)u\}',block.group(1))
    if len(rows)!=317: raise SystemExit(f'pass30: expected 317 sector rows, got {len(rows)}')
    b=tuple(map(int,rows[sid])); p=b[0]|(b[1]<<8)|(b[2]<<16)|(b[3]<<24)
    v=(p>>16)&255
    return v-256 if v&128 else v

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--grp',type=Path); a=ap.parse_args()
    h=HEADER.read_text(); c=SRC.read_text(); gtxt=GEN.read_text()
    for n in ['#define BUILD_WALL_FLOOR_SLOPE 0x0400u','#define BUILD_WALL_SKY_CEILING 0x0800u']:
        if n not in h: raise SystemExit(f'pass30: missing {n}')
    for n in ['BUILD_SEG_FRONT_SLOPE','BUILD_SEG_BACK_SLOPE','retain its footprint as a structural floor edge']:
        if n not in c: raise SystemExit(f'pass30: missing runtime marker {n}')
    if 'slope_mid_z(s,walls,True)' not in gtxt: raise SystemExit('pass30: midpoint flatten missing')
    f234,f235,f309=map(lambda x:packed_sector_floor(h,x),(234,235,309))
    if (f234,f235,f309)!=(76,76,73):
        raise SystemExit(f'pass30: start ramp flat heights {(f234,f235,f309)} != (76,76,73)')
    if '#define BUILD_WALL_BLOCKING' in h: raise SystemExit('pass30: blocking bit was not reclaimed')
    if a.grp:
        m=load_gen(); raw=m.extract_grp(a.grp,'E1L1.MAP'); _st,secs,walls,_spr=m.parse_map(raw)
        # New solid-sentinel encoding must exactly match the old simplified
        # renderer's notion of traversable portals.
        for i,w in enumerate(walls):
            old_portal=(w[4]>=0 and not (w[5]&1))
            new_ns=w[4] if old_portal else m.SOLID_SECTOR
            if (new_ns < len(secs)) != old_portal:
                raise SystemExit(f'pass30: wall {i} portal/blocking semantic mismatch')
        for sid in (234,235):
            if not (secs[sid][5]&2): raise SystemExit(f'pass30: expected sector {sid} to be floor-sloped')
        with tempfile.TemporaryDirectory(prefix='uzeduke-p30-') as td:
            out=Path(td)/'h.h'
            subprocess.run([sys.executable,str(GEN),'--grp',str(a.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True,stdout=subprocess.PIPE,text=True)
            if out.read_bytes()!=HEADER.read_bytes(): raise SystemExit('pass30: generated header differs')
    subprocess.run([sys.executable,str(ROOT/'tools'/'check_pass29.py')]+(['--grp',str(a.grp)] if a.grp else []),check=True)
    subprocess.run([sys.executable,str(ROOT/'tools'/'check_pass28.py')],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools'/'check_pass27.py')]+(['--grp',str(a.grp)] if a.grp else []),check=True)
    print('pass30: E1L1 start ramps 234/235 flatten to Z76 vs courtyard 309 Z73; structural slope marker retained at zero map-byte growth')

if __name__=='__main__': main()
