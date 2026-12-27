#!/usr/bin/env python3
from pathlib import Path
import re, sys
if len(sys.argv) != 4:
    raise SystemExit('usage: validate_ram_tile_budget.py ASTROSTACK.c AstroPile.h Makefile')
src=Path(sys.argv[1]).read_text()
hdr=Path(sys.argv[2]).read_text()
make=Path(sys.argv[3]).read_text()

def need(ok,msg):
    if not ok: raise SystemExit('FAIL: '+msg)

m=re.search(r'#define\s+MAX_PARTICLES\s+(\d+)',hdr)
need(m is not None,'MAX_PARTICLES missing')
max_particles=int(m.group(1))
need(max_particles == 6,'expected six particle slots')
need(make.count('-DRAM_TILES_COUNT=16 -DMAX_SPRITES=8') >= 2,
     'BASE and EX must reserve 16 RAM tiles and 8 sprite descriptors')
# Score particle X/Y are converted from tile coordinates by <<3. Runtime motion
# changes only Y, so X remains 8-pixel aligned. One 8x8 sprite therefore spans
# one tile horizontally and at most two vertically.
need('icon_x <<= 3;//convert to sprite coords' in src,'particle X must start tile-aligned')
need('icon_y <<= 3;//convert to sprite coords' in src,'particle Y must start tile-aligned')
need('particles[i].y--;' in src,'particle motion must remain vertical-only')
need('particles[i].x--' not in src and 'particles[i].x++' not in src,
     'particle runtime X movement would invalidate the two-tile footprint bound')
worst=max_particles*2
need(worst == 12,'unexpected compositor footprint calculation')
need(16 >= worst+4,'16 RAM tiles must preserve four tiles of compositor margin')
need('(RAM_TILES_COUNT + ASTROSTACK_ROM_TILE_COUNT) > 256' in hdr,
     'tile-table guard must reject overflow rather than require exact fill')
print('Astrostack RAM-tile budget validation passed:')
print(f'- {max_particles} particles x at most 2 touched cells = {worst} worst-case RAM tiles')
print('- BASE/EX reserve 16 RAM tiles (4-tile margin)')
print('- 8 sprite descriptors cover all 6 particle slots')
print('- unused upper Mode 3 tile indices are permitted')
