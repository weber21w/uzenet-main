#!/usr/bin/env python3
"""Verify surface silhouettes independently of the asset generator."""
import sys
from pathlib import Path
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from validate_graphics_contract import asm_symbol_values,array_values
from validate_mode13_blitter import EXT_TO_STD
bg=asm_symbol_values(root/'arcade/generated/game_tiles.s','arcade_game_tiles')
old=asm_symbol_values(root/'data/graphics/generated_assets.S','game_tiles')
codes=array_values(root/'arcade/generated/game_assets.inc','arcade_tile_codes')
# Native BG3, independently checked pixel-for-pixel against a MAME screen.
shape=['88888888']*6+['18811881','11111611']
blue=2
assert codes[77]==126
assert all(codes[s]==0x8d for s in (39,78,79)) and all(codes[s]==0x7e for s in (59,92,93))
for d in range(4):
 for t in (13,15,16,17,18):
  if d*20+t in (32,33,35,36,37,38,52,53,55,56,57,58,72,73,75,76,77,78):continue
  assert all(EXT_TO_STD[v]==blue|(blue<<4) for v in bg[(d*20+t)*32:(d*20+t+1)*32])
for y in range(8):
 for x in range(8):
  actual=(EXT_TO_STD[bg[77*32+y*4+x//2]]>>(4*(x&1)))&15
  soil=(EXT_TO_STD[old[5*32+y*4+x//2]]>>(4*(x&1)))&15
  assert actual==(blue if shape[y][x]=='8' else soil),(x,y,actual)
print('Surface tiles: PASS (64 native edge pixels, blue sky, retained soil; ROM-only)')
