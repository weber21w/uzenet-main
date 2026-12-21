#!/usr/bin/env python3
from __future__ import annotations
import argparse, re
from pathlib import Path
from PIL import Image
TOKEN_RE = re.compile(r'\b[A-Za-z_][A-Za-z0-9_]*\b')

def parse_numeric_defines(text: str, env: dict[str,int]) -> None:
    for line in text.splitlines():
        m = re.match(r'\s*#define\s+([A-Za-z_][A-Za-z0-9_]*)\s+(.+?)\s*(?:/\*.*)?$', line)
        if not m:
            continue
        name, expr = m.groups()
        if '(' in name:
            continue
        expr = expr.split('//')[0].strip()
        for _ in range(40):
            new = TOKEN_RE.sub(lambda mm: str(env[mm.group(0)]) if mm.group(0) in env else mm.group(0), expr)
            if new == expr:
                break
            expr = new
        if re.fullmatch(r'[0-9+\-() ]+', expr):
            try:
                env[name] = int(eval(expr, {'__builtins__': {}}, {}))
            except Exception:
                pass

def parse_map_tokens(path: Path) -> list[list[str]]:
    text = path.read_text()
    body = text.split('const char GameMaps[] PROGMEM = {',1)[1].split('};',1)[0]
    body = re.sub(r'/\*.*?\*/', '', body, flags=re.S)
    body = re.sub(r'//.*', '', body)
    toks = [t.strip() for t in body.replace('\n',' ').split(',') if t.strip()]
    if len(toks) != 15*11:
        raise SystemExit(f'{path}: expected 165 map cells, found {len(toks)}')
    return [toks[y*15:(y+1)*15] for y in range(11)]

def main() -> None:
    ap = argparse.ArgumentParser(description='Render a 1:1 16x16-metatile image of a MegaBomber map using exact leveltiles art.')
    ap.add_argument('mapnum', type=int)
    ap.add_argument('output', type=Path)
    ap.add_argument('--root', type=Path, default=Path(__file__).resolve().parents[1])
    ap.add_argument('--show-playerstart', action='store_true')
    args = ap.parse_args()
    d = args.root / 'data' / 'graphics' / f'map{args.mapnum}'
    leveltiles = Image.open(d / 'leveltiles.png').convert('RGBA')
    map_inc = (d / 'map.inc').read_text()
    tileoffs = (d / 'tileoffsets.inc').read_text()
    env: dict[str,int] = {}
    parse_numeric_defines(tileoffs, env)
    parse_numeric_defines(map_inc, env)
    floor_val = env.get('FLOOR', env.get('F', 0))
    player_val = env.get('PLAYERSTART', env.get('P', 254))
    grid = parse_map_tokens(d / 'map.inc')
    out = Image.new('RGBA', (15*16, 11*16), (0,0,0,0))
    for y,row in enumerate(grid):
        for x,tok in enumerate(row):
            if tok not in env:
                raise SystemExit(f'Unknown map token {tok!r} in map{args.mapnum}')
            val = env[tok]
            if (not args.show_playerstart) and val == player_val:
                val = floor_val
            if val >= 254:
                val = floor_val
            sy = (val // 4) * 16
            tile = leveltiles.crop((0, sy, 16, sy+16))
            out.paste(tile, (x*16, y*16))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    out.save(args.output)
    print(f'Wrote {args.output} ({out.width}x{out.height}) from map{args.mapnum}')

if __name__ == '__main__':
    main()
