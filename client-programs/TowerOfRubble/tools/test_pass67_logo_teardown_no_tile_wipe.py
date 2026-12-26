#!/usr/bin/env python3
"""Pass 67/68 regression: D3th logo teardown must not expose reused RAM tiles."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
src = (root / 'TowerOfRubble.c').read_text()

intro_start = src.index('for(u8 frame=0;frame<TOR_DA_SEQUENCE_FRAMES;frame++)')
intro_end = src.index('/*\n\t * Cache the title', intro_start)
intro_tail = src[intro_start:intro_end]

if 'for(u16 i=0;i<20U*64U;i++)' in intro_tail or 'ram_tiles[i]=0' in intro_tail:
    raise SystemExit('FAIL: logo RAM-tile pixels are wiped during teardown')
if 'FadeOut(2,1);' not in intro_tail or 'TorClearScreenToRomBlank();' not in intro_tail:
    raise SystemExit('FAIL: teardown must blank the whole screen and fade before ram_tiles reuse')
if intro_tail.index('TorClearScreenToRomBlank();') > intro_tail.index('FadeOut(2,1);'):
    raise SystemExit('FAIL: final narrow logo frame remains visible during fade-out')

print('PASS: logo teardown avoids exposing mutable RAM tiles')
