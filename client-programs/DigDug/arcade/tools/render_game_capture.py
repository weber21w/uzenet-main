#!/usr/bin/env python3
"""Render a linked compositor SRAM snapshot, including its admitted RAM tiles."""
from pathlib import Path
import argparse,json,sys
from PIL import Image
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from validate_graphics_contract import asm_symbol_values,array_values
from validate_mode13_blitter import EXT_TO_STD
p=argparse.ArgumentParser();p.add_argument('snapshot',type=Path);p.add_argument('output',type=Path);p.add_argument('--world',action='store_true');p.add_argument('--height',type=int,default=200);a=p.parse_args()
state=json.loads(a.snapshot.read_text(encoding='utf-8-sig'));m=state['values']*2;s={k:v-0x800000 for k,v in state['symbols'].items()}
bank=m[s['tile_table_lo']]+256*m[s['tile_table_hi']]
rom=asm_symbol_values(root/'arcade/generated/game_tiles.s','arcade_title_tiles' if bank==state['symbols'].get('arcade_title_tiles') else 'arcade_tutorial_tiles' if bank==state['symbols'].get('arcade_tutorial_tiles') else 'arcade_game_tiles')
palette=array_values(root/'data/graphics/graphics.inc','game_palette')
colours=[((v&7)*255//7,((v>>3)&7)*255//7,((v>>6)&3)*255//3) for v in palette]
cells={}
for n in range(m[s['free_tile_index']]):
    at=s['ram_tiles_restore']+3*n;pos=m[at]+256*m[at+1]-s['vram']
    cells[pos]=m[s['ram_tiles']+32*n:s['ram_tiles']+32*(n+1)]
im=Image.new('RGB',(224,288));pixels=im.load()
fixed='arcade_hud_pointers' in s and m[s['arcade_render_scene']]&1
for pos in range(1008):
    if fixed and (pos<56 or ('arcade_scene_spill' in s and pos>=952)):continue
    tile=m[s['vram']+pos]-128;assert 0<=tile<128
    data=cells.get(pos,rom[tile*32:(tile+1)*32])
    for y in range(8):
        for x in range(8):
            colour=(EXT_TO_STD[data[y*4+x//2]]>>(4*(x&1)))&15
            pixels[pos%28*8+x,pos//28*8+y]=colours[colour] if colour<len(colours) else (255,0,255)
if not a.world:
    camera=m[s['arcade_camera_y']]
    wide='render_hud_line' in s
    fixed=wide and m[s['arcade_render_scene']]&1
    scrolling="dd_scrolling_hud" in s
    hud_lines=max(0,16-camera) if fixed and scrolling else (8 if fixed else 0)
    top=max(16,camera) if fixed and scrolling else camera
    height=a.height-hud_lines
    body=im.crop((0,top,224,top+height))
    im=Image.new('RGB',(256 if wide else 224,a.height))
    im.paste(body,(16 if wide else 0,hud_lines))
    if fixed:
        pixels=im.load()
        for col in range(32):
            at=s['arcade_hud_pointers']+col*2
            address=m[at]+256*m[at+1]
            tile=(address-state['symbols']['arcade_game_tiles'])//32;assert 0<=tile<128
            data=rom[tile*32:(tile+1)*32]
            for y in range(hud_lines):
                source_y=y+(camera-8 if scrolling else 0)
                for x in range(8):
                    colour=(EXT_TO_STD[data[source_y*4+x//2]]>>(4*(x&1)))&15
                    pixels[col*8+x,y]=colours[colour]

im.resize((im.width*3,im.height*3),Image.Resampling.NEAREST).convert('RGBA').save(a.output)
print(a.output)
