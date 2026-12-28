#!/usr/bin/env python3
"""Run the actual cropped hose assembly through offsets, flips and bank isolation."""
from pathlib import Path
import json
from blitter_runner import BlitterRunner,load_validation
from mode13_sprite_atlas import build_corrected_sprite_tiles
from build_graphics_inc import extract_values
root=Path(__file__).resolve().parents[1]
v=load_validation(root);runner=BlitterRunner(root/'kernel_local/blitter_turbo.s','fast',v)
source,_,_=build_corrected_sprite_tiles(root/'data/graphics',extract_values(root/'data/graphics/ddsprites.inc','sprite_tiles'))
destination=bytes([v.STD_TO_EXT[0x34]])*32;cases=0;saved=[]
for index in (166,167,168):
    tile=bytes(source[index*32:(index+1)*32]);assert tile[20:]==b'\xff'*12
    for dx in range(8):
        for dy in range(8):
            for tx in range(2):
                for ty in range(2):
                    for fx in (False,True):
                        for fy in (False,True):
                            kwargs=dict(dx=dx,dy=dy,xtile=tx,ytile=ty,flip_x=fx,flip_y=fy)
                            expected=v.reference(tile,bytearray(destination),**kwargs)
                            cycles,actual=runner.run(tile,destination,tile_index=index,extra_flags=32,**kwargs)
                            assert actual==expected,(index,kwargs)
                            if dx and not dy and not ty and not fy:
                                baseline,_=runner.run(tile,destination,**kwargs)
                                saved.append(baseline-cycles)
                            cases+=1
    # Identical numeric tile IDs in other banks may use every row.
    opaque=bytes([0x12])*32
    for bank in (1,2,3):
        for dx in range(8):
            kwargs=dict(dx=dx,dy=0,xtile=0,ytile=0,flip_x=False,flip_y=False)
            _,actual=runner.run(opaque,destination,tile_index=index,bank=bank,extra_flags=32,**kwargs)
            assert actual==v.reference(opaque,bytearray(destination),**kwargs)
            cases+=1
assert min(saved)>0
(root/'default/hose-blitter.json').write_text(json.dumps({'pixel_cases':cases,'saved_cycles_per_fragment':[min(saved),max(saved)]})+'\n')
print(f'Sparse hose AVR: PASS ({cases} pixel cases, offsets/flips/banks/unused flags; saves {min(saved)}..{max(saved)} cycles per unaligned-X fragment)')
