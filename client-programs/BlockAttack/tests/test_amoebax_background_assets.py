#!/usr/bin/env python3
from pathlib import Path
import re
from PIL import Image

root = Path(__file__).resolve().parents[1]
src = Image.open(root / 'Assets' / 'amoebax_backgrounds.png')
preview = Image.open(root / 'Assets' / 'blockattack_amoebax_background_preview.png')
assert src.size == (240, 208 * 8)
assert preview.size == src.size

inc = (root / 'data' / 'blockattack_bg_maps.inc').read_text()
assert 'ba_amoebax_bg_theme_base[8]' in inc
assert '{ 133u, 137u, 141u, 145u, 197u, 201u, 205u, 209u }' in inc
assert '#define BA_AMOEBAX_BG_MAP_PACKED_BYTES 51u' in inc
assert '#define BA_AMOEBAX_BG_BLACK_PACKED_BYTES 26u' in inc
assert 'ba_amoebax_bg_black[8][26]' in inc
m = re.search(r'ba_amoebax_bg_map\[8\]\[51\].*?=\s*\{(.*?)\n\};\nstatic const u8 ba_amoebax_bg_black', inc, re.S)
assert m
vals = [int(v, 16) for v in re.findall(r'0x([0-9A-Fa-f]{2})u', m.group(1))]
assert len(vals) == 8 * 51, len(vals)
# Every packed byte represents four local tile IDs in the 0..3 range by construction.
for v in vals:
    assert all(((v >> shift) & 3) <= 3 for shift in (0, 2, 4, 6))
mb = re.search(r'ba_amoebax_bg_black\[8\]\[26\].*?=\s*\{(.*?)\n\};', inc, re.S)
assert mb
black_vals = [int(v, 16) for v in re.findall(r'0x([0-9A-Fa-f]{2})u', mb.group(1))]
assert len(black_vals) == 8 * 26, len(black_vals)

# The compact importer must preserve Amoebax's original tile-ID pattern.
# Block Attack remaps each source tile ID to its residue class (0..3), while
# using Amoebax's fully decorated bottom border row for both top HUD rows.
source_dir = root / 'Assets' / 'amoebax_bg_source'
def unpack2(data, count):
    out = []
    for value in data:
        for shift in (0, 2, 4, 6):
            out.append((value >> shift) & 3)
            if len(out) == count:
                return out
    return out

for theme in range(8):
    raw = (source_dir / f'bg{theme}.map').read_bytes()
    assert len(raw) == 780
    # Pull this theme's packed map bytes from the generated include.
    theme_vals = vals[theme * 51:(theme + 1) * 51]
    actual = unpack2(theme_vals, 204)
    expected = []
    for ty in range(2):
        for tx in range(30):
            expected.append(raw[25 * 30 + tx] & 3)
    for ty in range(2, 26):
        for tx in (0, 13, 14, 15, 16, 29):
            sid = raw[ty * 30 + tx]
            expected.append(0 if sid == 0xff else (sid & 3))
    assert actual == expected, theme
    # The replacement top status band contains no blank-map cells.
    theme_black = black_vals[theme * 26:(theme + 1) * 26]
    for idx in range(60):
        assert not (theme_black[idx >> 3] & (1 << (idx & 7))), (theme, idx)

hdr = (root / 'ba_render.h').read_text()
video = (root / 'ba_video.c').read_text()
assert '#define BA_BG_THEME_COUNT 8u' in hdr
assert 'BA_TILE_BG_EXTRA_BASE 197u' in hdr
assert 'theme & (BA_BG_THEME_COUNT - 1u)' in video
# Black is encoded separately, so none of the 32 precious per-theme ROM tiles is a duplicate blank.
tiles_c = (root / 'data' / 'blockattack_tiles.c').read_text()
tile_vals = [int(v, 16) for v in re.findall(r'0x([0-9A-Fa-f]{2})', tiles_c)]
for base in (133,137,141,145,197,201,205,209):
    for tile in range(base, base + 4):
        assert any(tile_vals[tile*64:(tile+1)*64]), (base, tile)
print('Amoebax background import: 8 themes, four art tiles each, packed blank mask')
