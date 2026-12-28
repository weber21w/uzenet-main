#!/usr/bin/env python3
"""Verify every title glyph survives conversion, deduplication and remapping."""
from pathlib import Path
from build_graphics_inc import extract_values, title_font_tiles, TITLE_REPLACEMENT_SLOT

root = Path(__file__).resolve().parents[1]
graphics = root / 'data/graphics'
source = extract_values(graphics / 'ddtitle.inc', 'title_tiles')
glyphs = title_font_tiles(graphics, source)
lookup = extract_values(graphics / 'maps/generated.inc', 'title_font_tiles')
assert lookup == glyphs
assert len(lookup) == 36
assert TITLE_REPLACEMENT_SLOT not in lookup, 'overflow artwork must not replace Z or another glyph'
assert all(0 <= index < 128 for index in lookup)
assembly = (graphics / 'generated_assets.S').read_text()
title_bytes = assembly.split('title_tiles:', 1)[1].split('.size title_tiles', 1)[0]
import re
actual = [int(x, 16) for x in re.findall(r'0x([0-9a-f]{2})', title_bytes)]
for index in lookup:
    assert actual[index*32:(index+1)*32] == source[index*32:(index+1)*32]
game = (root / 'digdug.c').read_text()
assert 'SetFont(' not in game, 'all title text must use the generated glyph map'
assert 'DD_VRAM_ROM_TILE(51)' not in game, 'high-score background must use blank tile zero'
print('Title font pixels: PASS (36 glyphs, final atlas, overflow isolation, legacy callers removed)')
