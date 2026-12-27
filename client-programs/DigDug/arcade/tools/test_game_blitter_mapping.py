#!/usr/bin/env python3
"""Execute the game's remapped hose classifier and nearby inflated actor tiles."""
from pathlib import Path
import sys,json
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from blitter_runner import BlitterRunner,load_validation,fast_to_standard
from validate_graphics_contract import asm_symbol_values
v=load_validation(root)
runner=BlitterRunner(root/'arcade/generated/game_blitter_turbo.s','fast',v)
meta=json.loads((root/'arcade/generated/game-assets.json').read_text())
source=fast_to_standard(asm_symbol_values(root/'arcade/generated/game_sprite_assets.s','sprite_tiles'),v.EXT_TO_STD)
hose=meta['sprite_source_indices'].index(166)
indices=sorted(set(range(hose,hose+6))|set(range(166,177)))
destination=bytes([v.STD_TO_EXT[0x34]])*32;cases=0
for index in indices:
    tile=source[index*32:index*32+32]
    for dx,dy in ((0,0),(4,0),(3,5),(6,5)):
        for tx in range(2):
            for ty in range(2):
                for fx in (False,True):
                    for fy in (False,True):
                        kwargs=dict(dx=dx,dy=dy,xtile=tx,ytile=ty,flip_x=fx,flip_y=fy)
                        _,actual=runner.run(tile,destination,tile_index=index,**kwargs)
                        assert actual==v.reference(tile,bytearray(destination),**kwargs),(index,kwargs)
                        cases+=1
    for bank in (1,2,3):
        opaque=bytes([0x12])*32;kwargs=dict(dx=4,dy=0,xtile=0,ytile=0,flip_x=True,flip_y=False)
        _,actual=runner.run(opaque,destination,tile_index=index,bank=bank,**kwargs)
        assert actual==v.reference(opaque,bytearray(destination),**kwargs)
        cases+=1
print(f'Remapped game blitter: PASS ({cases} executed assembly pixel cases; six hose and nearby inflation tiles, fragments/flips/bank isolation)')
