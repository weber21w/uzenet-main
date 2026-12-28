#!/usr/bin/env python3
"""Render linked-format large actor frames for asset QA."""
from pathlib import Path
from PIL import Image,ImageDraw
from blit_codec import decode
from mode13_sprite_atlas import read_indexed_png
from validate_graphics_contract import asm_symbol_values,array_values,compose_large_frame
root=Path(__file__).resolve().parents[1]
g=root/'data/graphics'
tiles=decode(asm_symbol_values(g/'generated_assets.S','sprite_tiles'))
frames=array_values(g/'maps/spritemaps.inc','sprite_frames')
flags=array_values(g/'maps/spritemaps.inc','sprite_flags')
palette=read_indexed_png(g/'ddpalette.png')[2]+[(0,0,0)]
canvas=Image.new('RGB',(6*112,2*124),(24,24,24));draw=ImageDraw.Draw(canvas)
for frame in range(116,128):
    art=Image.new('RGB',(24,24))
    art.putdata([palette[p] for row in compose_large_frame(tiles,frames,flags,frame) for p in row])
    x=((frame-116)%6)*112;y=((frame-116)//6)*124
    canvas.paste(art.resize((96,96),Image.Resampling.NEAREST),(x+8,y+18))
    draw.text((x+8,y+2),str(frame),fill=(255,255,255))
canvas.save(root/'default/large-actors.png')
