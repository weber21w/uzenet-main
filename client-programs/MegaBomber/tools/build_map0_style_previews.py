#!/usr/bin/env python3
"""Build MegaBomber's map0-style preview PNGs from exact runtime tile bytes.

This is deterministic asset composition, not generative imagery.  Every output
pixel comes from the actual MapTiles[] bytes compiled into that map ROM.  The
script uses only the floor, soft-block, and hard-block 16x16 metatiles and the
same 7x7 structural sampling pattern embodied by the hand-authored preview0.

No resize, interpolation, approximate color conversion, or synthesized pixels
are used.  The resulting 112x112 PNGs are exact Uzebox BBGGGRRR colors and can
be fed directly to tools/build_preview.py.

Default auto-maintained previews: 9, 12, 14..28.
Manual previews 0..8, 10, 11, and 13 are never touched unless explicitly named
with --indices.
"""
from pathlib import Path
from PIL import Image
import argparse, re

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_INDICES = [9, 12] + list(range(14, 29))
SAMPLE_X = (0, 1, 4, 7, 10, 13, 14)
SAMPLE_Y = (0, 1, 2, 5, 8, 9, 10)

# Special logical cells reduced to the nearest structural class.
# Gimmicks that occupy ordinary walkable floor stay floor.  Pipe Panic's pipe
# cells are solid to players/bombs, so they become the map's normal hard block.
SPECIAL_ROLE = {
    9:  {'H':'W','G':'F','U':'F','D':'F','R':'F','L':'F'},
    13: {'T':'W'},
    15: {'CT':'W','CB':'W','CLT':'W','CRT':'W','CLB':'W','CRB':'W','H':'W'},
    16: {'MAGNET_LEFT_0':'W','MAGNET_RIGHT_0':'W',
         'GATE_BLUE_TOP':'W','GATE_BLUE_LEFT':'W',
         'GATE_EMPTY_RIGHT':'F','GATE_EMPTY_BOTTOM':'F'},
    18: {'H':'W'},
    19: {'AU':'F','AD':'F','AL':'F','AR':'F','CU':'F','CD':'F','CL':'F','CR':'F'},
    20: {'Q':'F','H':'F','V':'F','LD':'F','RD':'F','LU':'F','RU':'F'},
    21: {'D':'W'},
    22: {'AU':'F','AD':'F','AL':'F','AR':'F'},
    23: {'R':'F','U':'F'},
    24: {k:'W' for k in ('PV0','PV1','PH0','PH1','PX','PTU','PTD','PTL','PTR')},
    26: {'Q':'F'},
    28: {'N':'F'},
}


def rgb(v: int):
    """Uzebox BBGGGRRR byte -> exact RGB representation used by build_preview."""
    return (round((v & 7) * 255 / 7),
            round(((v >> 3) & 7) * 255 / 7),
            round(((v >> 6) & 3) * 255 / 3))


def map_tokens(index: int):
    p = ROOT / f'data/graphics/map{index}/map.inc'
    text = p.read_text()
    try:
        body = text.split('const char GameMaps[] PROGMEM = {', 1)[1].split('};', 1)[0]
    except IndexError:
        raise SystemExit(f'{p}: GameMaps[] not found')
    body = re.sub(r'/\*.*?\*/', '', body, flags=re.S)
    body = re.sub(r'//.*', '', body)
    tok = [t.strip() for t in body.replace('\n', ' ').split(',') if t.strip()]
    if len(tok) != 15 * 11:
        raise SystemExit(f'{p}: expected 165 logical cells, got {len(tok)}')
    return [tok[y*15:(y+1)*15] for y in range(11)]


def resolve_defines(index: int):
    p = ROOT / f'data/graphics/map{index}/tileoffsets.inc'
    env = {}
    for line in p.read_text().splitlines():
        m = re.match(r'\s*#define\s+([A-Z0-9_]+)\s+(.+?)\s*(?:/\*.*)?$', line)
        if not m:
            continue
        name, expr = m.groups()
        if '(' in name:
            continue
        expr = expr.split('//', 1)[0].strip()
        for _ in range(32):
            old = expr
            for key, val in env.items():
                expr = re.sub(rf'\b{re.escape(key)}\b', str(val), expr)
            if expr == old:
                break
        if re.fullmatch(r'[0-9+\-() ]+', expr):
            try:
                env[name] = int(eval(expr, {'__builtins__': {}}, {}))
            except Exception:
                pass
    return env


def runtime_banks(index: int, defs):
    """Read exact standard/special 8x8 tile bytes used by the ROM."""
    p = ROOT / f'data/graphics/map{index}/tiles.inc'
    text = p.read_text()
    try:
        body = text.split('const char MapTiles[] PROGMEM ={', 1)[1].split('};', 1)[0]
    except IndexError:
        raise SystemExit(f'{p}: MapTiles[] not found')
    vals = [int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', body)]
    if len(vals) % 64:
        raise SystemExit(f'{p}: MapTiles[] byte count {len(vals)} is not divisible by 64')
    standard = [vals[n:n+64] for n in range(0, len(vals), 64)]

    special = []
    sp = ROOT / f'data/graphics/map{index}/specialtiles.inc'
    if sp.exists():
        sv = [int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', sp.read_text())]
        if len(sv) % 64:
            raise SystemExit(f'{sp}: special tile byte count {len(sv)} is not divisible by 64')
        special = [sv[n:n+64] for n in range(0, len(sv), 64)]
    return standard, special, defs.get('SPECIAL_START', 0x10000)


def global_tile(banks, tile_index: int):
    standard, special, special_start = banks
    if 0 <= tile_index < len(standard):
        return standard[tile_index]
    si = tile_index - special_start
    if 0 <= si < len(special):
        return special[si]
    raise SystemExit(
        f'global tile {tile_index} unavailable: standard=0..{len(standard)-1}, '
        f'special={special_start}..{special_start+len(special)-1}')


def metatile(banks, base: int):
    """Reassemble one 16x16 gameplay metatile from four exact runtime tiles."""
    out = Image.new('RGB', (16,16))
    for q,(dx,dy) in enumerate(((0,0),(8,0),(0,8),(8,8))):
        t = global_tile(banks, base + q)
        im = Image.new('RGB', (8,8))
        im.putdata([rgb(v) for v in t])
        out.paste(im, (dx,dy))
    return out


def structural_role(index: int, token: str):
    if token in ('F', 'P'):
        return 'F'
    if token == 'B':
        return 'B'
    if token == 'W':
        return 'W'
    return SPECIAL_ROLE.get(index, {}).get(token, 'F')


def unique_8x8_count(img: Image.Image):
    seen = set()
    for y in range(0, 112, 8):
        for x in range(0, 112, 8):
            seen.add(img.crop((x,y,x+8,y+8)).tobytes())
    return len(seen)


def build(index: int, output_dir: Path):
    grid = map_tokens(index)
    defs = resolve_defines(index)
    banks = runtime_banks(index, defs)
    bases = {
        'F': defs.get('FLOOR_START', 0),
        'B': defs.get('BLOCK_START', 4),
        'W': defs.get('WALL_START', 32),
    }
    art = {}
    out = Image.new('RGB', (112,112))
    roles = []
    for oy, sy in enumerate(SAMPLE_Y):
        row = []
        for ox, sx in enumerate(SAMPLE_X):
            role = structural_role(index, grid[sy][sx])
            row.append(role)
            if role not in art:
                art[role] = metatile(banks, bases[role])
            out.paste(art[role], (ox*16, oy*16))
        roles.append(''.join(row))
    output_dir.mkdir(parents=True, exist_ok=True)
    path = output_dir / f'preview{index}.png'
    out.save(path)
    print(f'{path}: {unique_8x8_count(out)} unique 8x8 tiles')
    for r in roles:
        print('  ' + r)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--indices', nargs='*', type=int, default=DEFAULT_INDICES)
    ap.add_argument('--output-dir', type=Path, default=ROOT/'data/previews')
    args = ap.parse_args()
    for i in args.indices:
        if not 0 <= i <= 28:
            raise SystemExit(f'preview index out of range: {i}')
        build(i, args.output_dir)

if __name__ == '__main__':
    main()
