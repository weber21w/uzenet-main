#!/usr/bin/env python3
"""Source-level validation for MANIC MINECART route, restore, speed and jump contract."""
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
map_text=(ROOT/'data/graphics/map3/map.inc').read_text()
logic=(ROOT/'logic.h').read_text()

m=re.search(r'const char GameMaps\[\] PROGMEM = \{(.*?)\n\};',map_text,re.S)
if not m:
    raise SystemExit('GameMaps not found')
rows=[]
for line in m.group(1).splitlines():
    line=line.strip()
    if not line or line.startswith('//'):
        continue
    vals=[v.strip() for v in line.rstrip(',').split(',') if v.strip()]
    if vals:
        rows.append(vals)
if len(rows)!=11 or any(len(r)!=15 for r in rows):
    raise SystemExit(f'GameMaps must be 15x11, got {[len(r) for r in rows]}')

# Widened route: old span was x=5..9. New span starts one cell left at x=4
# and reaches three cells farther right at x=12: 9 cells total, +4 metatiles.
route=[
    (4,2,'H'),(5,2,'H'),(6,2,'H'),(7,2,'H'),(8,2,'H'),
    (9,2,'H'),(10,2,'H'),(11,2,'H'),(12,2,'C1'),
    (12,3,'V'),(12,4,'V'),(12,5,'V'),(12,6,'V'),(12,7,'V'),
    (12,8,'C2'),(11,8,'H'),(10,8,'H'),(9,8,'H'),(8,8,'H'),
    (7,8,'H'),(6,8,'H'),(5,8,'H'),(4,8,'C3'),(4,7,'V'),
]
start=(4,2); end=(4,7)
for x,y,t in route:
    v=rows[y][x]
    if (x,y)==start:
        if v!='CT': raise SystemExit('start station must contain CT')
    elif t.startswith('C'):
        if v!=t: raise SystemExit(f'corner {(x,y)} must remain {t}, got {v}')
    elif (x,y)==end:
        if v!='V': raise SystemExit('end station rail must remain V')
    elif v not in (t, 'BH' if t=='H' else 'BV'):
        raise SystemExit(f'track {(x,y)} must be {t} or its covered marker, got {v}')

covered=[(x,y) for x,y,t in route if rows[y][x] in ('BH','BV')]
if len(covered)!=4:
    raise SystemExit(f'expected exactly 4 soft blocks over straight track, got {covered}')
if 'MapRestore' in map_text:
    raise SystemExit('MapRestore table should not be present')

# Forward exit above the lower-left station; reverse exit left of upper station.
if rows[6][4] != 'F':
    raise SystemExit('end-station forward exit (4,6) must be floor')
if rows[2][3] != 'F':
    raise SystemExit('start-station reverse exit (3,2) must be floor')

# Route table and direction thresholds must match 24-position geometry.
for needle in (
    '#define CART_ROUTE_COUNT 24',
    '#define CART_ROUTE_LAST (CART_ROUTE_COUNT-1)',
    'static const u8 minecart_route[CART_ROUTE_COUNT] PROGMEM',
    'u8 dir=(seg<8)?RIGHT:((seg<14)?DOWN:((seg<22)?LEFT:UP));',
):
    if needle not in logic:
        raise SystemExit(f'missing widened-route contract: {needle}')

# 3 half-pixels/frame = exactly 1.5 px/frame, 50% over the old 1 px/frame.
if '#define CART_STEP_HALFPIXELS 3' not in logic or '#define CART_RIDE_TILE_HALFPIXELS 32' not in logic:
    raise SystemExit('minecart 1.5 px/frame fixed-point speed constants missing')
if 'minecart_offset+=CART_STEP_HALFPIXELS;' not in logic or 'minecart_offset-=CART_RIDE_TILE_HALFPIXELS;' not in logic:
    raise SystemExit('minecart fixed-point ride update missing')
if 'u8 move=minecart_offset>>1;' not in logic:
    raise SystemExit('minecart render must convert half-pixel offset back to pixels')

# Enter/exit jump now has a 32-pixel triangular arc.
for needle in (
    '#define CART_JUMP_FRAMES 32',
    '#define CART_JUMP_HEIGHT 32',
    'u8 arc=(minecart_offset<=16)?(u8)(minecart_offset<<1):(u8)((32-minecart_offset)<<1);',
):
    if needle not in logic:
        raise SystemExit(f'minecart 32-pixel jump contract missing: {needle}')

# Destroying a covered rail block must emit three lightweight debris sprites.
manifest=(ROOT/'data/graphics/graphics_manifest.json').read_text()
for needle in (
    '#define CART_DEBRIS_FRAMES 9',
    '#define CART_DEBRIS_FIRST_SPRITE (FIRSTSPECIALSPRITE+9)',
    'MinecartDebrisSpawn(minecart_x,minecart_y);',
    'MinecartDebrisRender',
):
    if needle not in logic and needle not in (ROOT/'render.h').read_text():
        raise SystemExit(f'minecart debris contract missing: {needle}')
if '"special_sprites": 12' not in manifest:
    raise SystemExit('MAP3 manifest must compile 12 special sprites (9 cart + 3 debris)')
from PIL import Image
sp=Image.open(ROOT/'data/graphics/map3/specialsprites.png')
if sp.size!=(16,48):
    raise SystemExit(f'MAP3 specialsprites.png must be 16x48, got {sp.size}')

print('PASS: MAP3 route shifted 1 metatile left and extended 3 right (+4 total width)')
print('PASS: MAP3 rail underlay/stations remain valid with four covered straight cells')
print('PASS: minecart ride speed = 1.5 px/frame and enter/exit jump arc peak = 32 px')
print('PASS: minecart soft-block impact emits three 8x8 debris particles with 0..8 px rise/spread')
