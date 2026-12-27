from pathlib import Path
from blitter_runner import BlitterRunner, load_validation
from build_graphics_inc import extract_values
from mode13_sprite_atlas import build_corrected_sprite_tiles
root=Path(__file__).resolve().parents[1]
v=load_validation(root)
runner=BlitterRunner(root/'kernel_local/blitter_turbo.s','fast',v)
pixels,_,_=build_corrected_sprite_tiles(root/'data/graphics',extract_values(root/'data/graphics/ddsprites.inc','sprite_tiles'))
total=0
for n in range(50):
    cycles,_=runner.run(bytes(pixels[(n%48)*32:(n%48+1)*32]), bytes([0])*32,
        dx=0,dy=0,xtile=0,ytile=0,flip_x=bool(n%4&1),flip_y=bool(n%4&2))
    total+=cycles
print('50 aligned source blits, assembly-only:',total)
