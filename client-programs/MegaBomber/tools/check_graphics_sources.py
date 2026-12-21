#!/usr/bin/env python3
"""Verify checked-in generated graphics agree exactly with their PNG sources."""
from pathlib import Path
import subprocess, sys

ROOT=Path(__file__).resolve().parents[1]
G=ROOT/'data'/'graphics'
FILES=[
    G/'bomber.inc',G/'death.inc',G/'bomb.inc',G/'block.inc',G/'pallet.inc',
    G/'frames.inc',G/'spriteoffsets.inc',G/'sprites.inc',
    G/'powerups.inc',G/'font.inc',
    G/'gui'/'guitiles.inc',
]
for m in range(29):
    d=G/f'map{m}'
    FILES += [d/'tiles.inc',d/'specialtiles.inc',d/'specialsprites.inc',d/'foreground.inc']
FILES += [G/'map15'/'packed_specialsprites.inc']
FILES += [G/'map27'/'igloo_map.inc', G/'map5'/'sandman_defs.inc', G/'map5'/'sandman_tiles.inc', G/'map5'/'sandman_map.inc', G/'map6'/'seesaw_defs.inc', G/'map6'/'seesaw_tiles.inc', G/'map6'/'seesaw_map.inc', G/'map10'/'seesaw_defs.inc', G/'map10'/'seesaw_tiles.inc', G/'map10'/'seesaw_map.inc']

TROPHY=ROOT/'data'/'TROPHY.DAT'
FILES.append(TROPHY)
before={p:p.read_bytes() for p in FILES}
subprocess.run([sys.executable,str(ROOT/'tools'/'rebuild_graphics.py')],check=True,cwd=ROOT)
subprocess.run([sys.executable,str(ROOT/'tools'/'rebuild_extra_maps.py')],check=True,cwd=ROOT,stdout=subprocess.DEVNULL)
subprocess.run([sys.executable,str(ROOT/'tools'/'rebuild_mystery_cart.py')],check=True,cwd=ROOT,stdout=subprocess.DEVNULL)
subprocess.run([sys.executable,str(ROOT/'tools'/'rebuild_decked_out.py')],check=True,cwd=ROOT,stdout=subprocess.DEVNULL)
subprocess.run([sys.executable,str(ROOT/'tools'/'strip_gameplay_timer_tiles.py')],check=True,cwd=ROOT,stdout=subprocess.DEVNULL)
subprocess.run([sys.executable,str(ROOT/'tools'/'build_trophy.py'),str(G/'gui'/'trophy-small.png'),str(G/'gui'/'titlelogo.png'),str(G/'sprites.png'),str(TROPHY)],check=True,cwd=ROOT,stdout=subprocess.DEVNULL)
subprocess.run([sys.executable,str(ROOT/'tools'/'rebuild_sprites.py')],check=True,cwd=ROOT,stdout=subprocess.DEVNULL)
subprocess.run([sys.executable,str(ROOT/'tools'/'optimize_map0_sprites.py')],check=True,cwd=ROOT,stdout=subprocess.DEVNULL)
changed=[p.relative_to(ROOT) for p in FILES if p.read_bytes()!=before[p]]
if changed:
    print('Generated graphics were stale; rebuild changed:')
    for p in changed: print(' ',p)
    raise SystemExit(1)
print(f'PASS: {len(FILES)-1} generated .inc files plus TROPHY.DAT exactly match PNG sources')
