#!/usr/bin/env python3
from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
p=root/'hud_tiles.c'
s=p.read_text()
# Count byte literals inside hudTiles initializer only.
m=re.search(r'hudTiles\s*\[[^\]]*\]\s*PROGMEM\s*=\s*\{(.*?)\};', s, re.S)
if not m:
    print('FAIL: hudTiles initializer not found')
    sys.exit(1)
vals=re.findall(r'0x[0-9A-Fa-f]{2}|\b\d+\b', m.group(1))
# Generator emits hexadecimal byte literals; filter exact hex to avoid comment numbers.
hexvals=re.findall(r'0x[0-9A-Fa-f]{2}', m.group(1))
hdr=(root/'hud_tiles.h').read_text()
tbm=re.search(r'#define\s+HUD_TILE_BYTES\s+(\d+)',hdr)
tile_bytes=int(tbm.group(1)) if tbm else 64
if len(hexvals) != 59*tile_bytes:
    print(f'FAIL: HUD bank is {len(hexvals)} bytes, expected {59*tile_bytes}')
    sys.exit(1)
h=(root/'hud.c').read_text()
for needle in ['HUD_TILE_ICON_NORMAL_BASE','HUD_TILE_BIGDIGIT_BASE']:
    if needle not in h:
        print(f'FAIL: missing {needle}')
        sys.exit(1)
need_alias=re.search(r'#define\s+HUD_TILE_ICON_DISABLED_BASE\s+HUD_TILE_ICON_NORMAL_BASE',hdr)
if not need_alias:
    print('FAIL: legacy disabled-icon base is not aliased to normal bank')
    sys.exit(1)
print(f'PASS HUD: 59 tiles / {len(hexvals)} bytes; zero-count skills reuse normal icons')
