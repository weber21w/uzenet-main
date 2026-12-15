#!/usr/bin/env python3
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
bg=(ROOT/'data'/'gameplay_bg.inc').read_text()
spr=(ROOT/'data'/'sprites.inc').read_text()

def body(name,text):
    m=re.search(rf'\b{name}\s*\[[^]]*\]\s*PROGMEM\s*=\s*\{{(.*?)\}};',text,re.S)
    if not m: raise SystemExit(f'missing {name}')
    return [int(v,16) for v in re.findall(r'0x([0-9A-Fa-f]{2})',m.group(1))]

mp=body('jnb_bg_map',bg)
tiles=body('tile_data',bg)
sprites=body('sprite_data',spr)
assert len(mp)==44*32
assert len(tiles)==207*64
assert max(mp)<192 and len(set(mp))==192
assert len(sprites)==198*64
assert 4*9*4 <= 198
print('asset validation: PASS')
print(f'  compact+HUD tiles: {len(tiles)} bytes; playfield map: {len(mp)} bytes')
print(f'  sprite bank: {len(sprites)} bytes / 198 tiles')
print('  player frames: 144 sprite tiles, 54 effect/object tiles remain')
