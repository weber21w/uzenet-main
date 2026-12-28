#!/usr/bin/env python3
"""Verify logical background IDs against independent source-sheet pixel crops."""
from pathlib import Path
from mode13_sprite_atlas import read_indexed_png, EXTENDED_TO_STANDARD
from validate_graphics_contract import asm_symbol_values
from build_graphics_inc import extract_values

root=Path(__file__).resolve().parents[1]
g=root/'data/graphics'
w,h,pixels=read_indexed_png(g/'ddgametiles.png')
_,_,palette_pixels=read_indexed_png(g/'ddpalette.png')
palette_set=set(palette_pixels)
palette=extract_values(g/'graphics.inc','game_palette')
tiles=asm_symbol_values(g/'generated_assets.S','game_tiles')
cases=[(0,0,0)]
for depth in range(4):
    cases += [(1+17*depth+q,q%2,1+9*depth+q//2) for q in range(4)]
    cases += [(5+17*depth,1,3+9*depth)]
    cases += [(6+17*depth+n,n%2,4+9*depth+n//2) for n in range(12)]
cases += [(69+n,n%2,37+n//2) for n in range(12)]
cases += [(124+q,q%2,43+q//2) for q in range(4)]
cases += [(86+n,n%2,45+n//2) for n in range(18)]
for slot,tx,ty in cases:
    actual=[]
    for code in tiles[slot*32:(slot+1)*32]:
        pair=EXTENDED_TO_STANDARD[code]
        actual += [palette[pair&15],palette[pair>>4]]
    expected=[]
    for y in range(8):
        for x in range(8):
            rgb=pixels[(ty*8+y)*w+tx*8+x]
            r,bg,b=rgb
            expected.append((r>>5)|((bg>>5)<<3)|((b>>6)<<6) if rgb in palette_set else 0)
    assert actual==expected,(slot,tx,ty)
    if slot in (5,22,39,56): assert all(actual), 'dirt swatch must not select the matte column'
game=(root/'digdug.c').read_text()
lives=game.split('static void DrawReserveLives(void){',1)[1].split('void DrawSidePanel()',1)[0]
assert 'DrawMetaTile(' in lives and ',124)' in lives
assert 'SetSprite(' not in lives and 'DrawMetaSprite(' not in lives
print(f'Background source pixels: PASS ({len(cases)} tiles: terrain, tunnels, flowers, HUD font and background-only lives)')
