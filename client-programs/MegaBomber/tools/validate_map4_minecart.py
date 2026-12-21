#!/usr/bin/env python3
"""Source validation for the dual MANIC MINECART track/cart contract."""
from pathlib import Path
import re
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
map_text=(ROOT/'data/graphics/map4/map.inc').read_text()
logic=(ROOT/'logic.h').read_text()
tileoffs=(ROOT/'data/graphics/map4/tileoffsets.inc').read_text()
defines=(ROOT/'data/graphics/map4/defines.inc').read_text()

m=re.search(r'const char GameMaps\[\] PROGMEM = \{(.*?)\n\};',map_text,re.S)
if not m: raise SystemExit('GameMaps not found')
rows=[]
for line in m.group(1).splitlines():
    line=line.strip()
    if not line or line.startswith('/*') or line.startswith('//'): continue
    vals=[v.strip() for v in line.rstrip(',').split(',') if v.strip()]
    if vals: rows.append(vals)
if len(rows)!=11 or any(len(r)!=15 for r in rows):
    raise SystemExit(f'GameMaps must be 15x11, got {[len(r) for r in rows]}')

# Left route: stations at (2,3)/(2,7), long vertical at x=6 (five-metatile width).
left=[
    (2,3,'V'),(2,2,'C0'),(3,2,'H'),(4,2,'H'),(5,2,'H'),(6,2,'C1'),
    (6,3,'V'),(6,4,'V'),(6,5,'V'),(6,6,'V'),(6,7,'V'),(6,8,'C2'),
    (5,8,'H'),(4,8,'H'),(3,8,'H'),(2,8,'C3'),(2,7,'V')
]
# Right route is shifted two metatiles inward: x=2/6 -> x=12/8.
mirror={'C0':'C1','C1':'C0','C2':'C3','C3':'C2','H':'H','V':'V'}
right=[(14-x,y,mirror[t]) for x,y,t in left]

for name,route in [('left',left),('right',right)]:
    for x,y,t in route:
        got=rows[y][x]
        allowed={t}
        if t=='H': allowed.add('BH')
        if t=='V': allowed.add('BV')
        if got not in allowed:
            raise SystemExit(f'{name} track {(x,y)} expected {sorted(allowed)}, got {got}')

# The single column between the loops remains non-rail.
for y in range(11):
    if rows[y][7] in {'V','H','C0','C1','C2','C3','CT'}:
        raise SystemExit(f'center gap x=7 contains rail at y={y}')

# Rails must never replace the normal permanent hardblock lattice.
for y in range(1,10,2):
    for x in range(1,14,2):
        if rows[y][x] != 'W':
            raise SystemExit(f'hardblock {(x,y)} was replaced by {rows[y][x]}')
for x,y in [(2,4),(2,6),(12,4),(12,6)]:
    if rows[y][x] != 'F':
        raise SystemExit(f'station exit {(x,y)} must be floor, got {rows[y][x]}')

# Endpoints are immutable vertical rail; MinecartReset overlays CT at one end.
for x,y in [(2,3),(2,7),(12,3),(12,7)]:
    if rows[y][x] != 'V': raise SystemExit(f'endpoint {(x,y)} must be V')

for needle in (
    '#define CART_COUNT 2',
    '#define CART_ROUTE_COUNT 17',
    'static const u8 minecart_route[CART_ROUTE_COUNT] PROGMEM',
    'u8 x=(u8)(14-(xy>>4));',
    'u8 bottom=(u8)(prand()&1);',
    'm->route_pos=bottom?(u8)(CART_ROUTE_REVERSE|CART_ROUTE_LAST):0;',
    'SetMapTile(m->x,m->y,CT);',
    'for(u8 c=0;c<CART_COUNT;c++)',
):
    if needle not in logic: raise SystemExit(f'missing dual-cart contract: {needle}')

for needle in (
    '#define C0 SPECIAL_START+24',
    '#define NUM_SPECIAL_TILES 28',
    '#define NUMSPECIALTILES 28',
):
    hay=map_text if 'C0' in needle else (tileoffs if 'NUM_SPECIAL_TILES' in needle else defines)
    if needle not in hay: raise SystemExit(f'missing fourth-corner contract: {needle}')


# Two authored 16x16 hard-wall frames are resident; runtime changes exactly
# one known-grid hardblock per video frame with a one-byte deterministic cursor.
assert '#define BLOCK_END BLOCK_START+19' in tileoffs
assert '#define WALL_END WALL_START+7' in tileoffs
for needle in (
    'MinecartAnimateOneWall()',
    'Toggle exactly one of the known 7x5 hardblocks per frame',
    'minecart_wall_rng',
    'if(++col==7)',
    'if(++row==5) row=0;',
    'never consumes gameplay/network prand() state',
    'MinecartUpdate();\n   /* Animate exactly one known-grid hardblock per frame; no arena scan. */\n   MinecartAnimateOneWall();',
):
    if needle not in logic: raise SystemExit(f'missing hardblock-animation contract: {needle}')

# Fourth corner source is explicit/editable and generation appends four tiles.
corner=Image.open(ROOT/'data/graphics/map4/minecart_corner_tl.png')
if corner.size!=(16,16): raise SystemExit(f'top-left corner source must be 16x16, got {corner.size}')
sp=(ROOT/'data/graphics/map4/specialtiles.inc').read_text()
if len(re.findall(r'/\* tile \d+ \*/',sp)) != 28:
    raise SystemExit('MAP4 specialtiles.inc must contain 28 8x8 tiles')

# Preserve ride speed, jump and per-cart debris.
for needle in (
    '#define CART_STEP_HALFPIXELS 3',
    '#define CART_RIDE_TILE_HALFPIXELS 32',
    '#define CART_JUMP_FRAMES 32',
    '#define CART_JUMP_HEIGHT 32',
    'MinecartDebrisSpawn(c,m->x,m->y);',
):
    if needle not in logic: raise SystemExit(f'missing motion/debris contract: {needle}')

assert '#define RANDOM_OPENINGS 16' in map_text
print('PASS: MANIC MINECART has two 17-cell routes with the right loop shifted inward two metatiles')
print('PASS: five-metatile loops use long verticals x=6/x=8, preserve every odd/odd hardblock, and retain eight extra softblocks')
print('PASS: both carts independently randomize top/bottom start each round')
print('PASS: missing top-left rail corner is compiled as a seventh 16x16 special metatile')
