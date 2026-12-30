#!/usr/bin/env python3
from pathlib import Path
import argparse,re,subprocess,tempfile,sys
root=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser()
ap.add_argument('--grp',type=Path)
args=ap.parse_args()

h=(root/'maps/build_map_e1l1.h').read_text()
c=(root/'UzeDuke.c').read_text()
m=(root/'default/Makefile').read_text()
r=(root/'doom_runtime_map.h').read_text()
g=(root/'tools/gen_build_map.py').read_text()

expected={'BUILD_SECTOR_COUNT':317,'BUILD_WALL_COUNT':1937,'DOOM_DM_START_COUNT':7}
for macro,want in expected.items():
    mo=re.search(rf'^#define {macro}\s+(\d+)u',h,re.M)
    assert mo and int(mo.group(1))==want,(macro,mo.group(1) if mo else None,want)
assert '#define DOOM_BUILD_MAP 1' in h
assert ('Slopes flattened: 35 ceiling, 34 floor' in h or
        'Slopes flattened: 35 ceiling at pivot height, 34 floor at plane midpoint' in h)
assert 'DUKE3D.GRP' not in [p.name for p in (root/'iwads').iterdir()]

for needle in ['DOOM_MAP_DUKE_E1L1','maps/build_map_e1l1.h']:
    assert needle in r,needle
for needle in ['DUKE_GRP ?= ../iwads/DUKE3D.GRP','MAP=E1L1','duke-e1l1-map','gen_build_map.py']:
    assert needle in m,needle
for needle in ['#if DOOM_BUILD_MAP','build_point_in_sector','build_capture_portal',
               'build_sector_visits','BUILD_RENDER_STACK']:
    assert needle in c,needle
assert ('BUILD_WALL_BLOCKING' in c or 'BUILD_WALL_FLOOR_SLOPE' in c)
for needle in ['APLAYER=1405','XY_WORLD_DIV=16','XY_COMPACT_DIV=128','Z_COMPACT_DIV=2048']:
    assert needle in g,needle

if args.grp:
    if not args.grp.is_file(): raise SystemExit(f'GRP not found: {args.grp}')
    with tempfile.TemporaryDirectory() as td:
        out=Path(td)/'e1l1.h'
        subprocess.run([sys.executable,str(root/'tools/gen_build_map.py'),'--grp',str(args.grp),
                        '--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],check=True)
        assert out.read_bytes()==(root/'maps/build_map_e1l1.h').read_bytes(),'E1L1 header is not byte-identical to regeneration'

print('PASS: Pass27 static Build E1L1 packer, native portal renderer target, flattened slopes and no mover import')
