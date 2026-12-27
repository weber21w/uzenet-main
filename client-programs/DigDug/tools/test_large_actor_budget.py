#!/usr/bin/env python3
"""Track the actual AVR cost of even-X inflated enemy artwork."""
from pathlib import Path
import json
from blitter_runner import BlitterRunner,load_validation,complete_sprite_cycles
from validate_graphics_contract import array_values
from mode13_sprite_atlas import build_corrected_sprite_tiles
from build_graphics_inc import extract_values

root=Path(__file__).resolve().parents[1]
validation=load_validation(root)
runner=BlitterRunner(root/'kernel_local/blitter_turbo.s','fast',validation)
destination=bytes([validation.STD_TO_EXT[0x34]])*32
source,_,_=build_corrected_sprite_tiles(root/'data/graphics',extract_values(root/'data/graphics/ddsprites.inc','sprite_tiles'))
frames=array_values(root/'data/graphics/maps/spritemaps.inc','sprite_frames')
cache={};maximum=0;cases=0
for frame in range(116,128):
    tiles=frames[464+(frame-116)*9:464+(frame-115)*9]
    assert len(tiles)==9 and 255 not in tiles
    for dx in (2,4,6):
        for dy in (1,4,7):
            for fx in (False,True):
                for fy in (False,True):
                    total=0
                    for tile in tiles:
                        key=(tile,dx,dy,fx,fy)
                        if key not in cache:
                            cache[key]=complete_sprite_cycles(runner,bytes(source[tile*32:(tile+1)*32]),dx,dy,fx,fy,destination)
                        total+=cache[key]
                    assert total<=15800,(frame,dx,dy,fx,fy,total)
                    maximum=max(maximum,total);cases+=1
(root/'default/large-actor-budget.json').write_text(json.dumps({'actor_cases':cases,'max_blitter_cycles':maximum,'bound':15800})+'\n')
print(f'Large actor AVR cost: PASS ({cases} actual actor costs, all 12 frames; maximum {maximum} cycles)')
