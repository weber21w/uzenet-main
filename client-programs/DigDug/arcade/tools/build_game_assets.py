#!/usr/bin/env python3
"""Arcade tunnel masks/round tables, retaining the port's deliberate soil colours."""
from pathlib import Path
import sys,json,math,subprocess,hashlib
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from validate_graphics_contract import asm_symbol_values,array_values
from validate_mode13_blitter import EXT_TO_STD,STD_TO_EXT
from blitter_runner import fast_to_standard,standard_to_fast
from tutorial_assets import build as build_tutorial
from fruit_popup_assets import build as build_fruit_popup
from fruit_popup_assets import append_words
from entrance_assets import build as build_entrance
assets=root/'assets/arcade';out=root/'arcade/generated';out.mkdir(exist_ok=True)
cpu0=b''.join((assets/f'dd1a.{n}').read_bytes() for n in range(1,5))
cpu1=b''.join((assets/f'dd1a.{n}').read_bytes() for n in (5,6))
chars=(assets/'dd1.9').read_bytes()
old=asm_symbol_values(root/'data/graphics/generated_assets.S','game_tiles')
codes=list(range(13))+[0x7e,0x7f,0x8c,0x8d,0x8e,0x8f,0x90]
tile_codes=codes*4+list(range(0x10,0x1a))+[12]*4+[14,15]+list(range(0x1a,0x34))+[127,140]+[12]*4
# Spare canonicalized sky duplicate: native background3 surface edge.
tile_codes[77]=0x7e
# Six unused slots hold authentic Namco surface round flowers (zero RAM tiles):
# top row 3 (39 small, 78/79 big) = sky 0x8d; bottom row 4 (59 small, 92/93 big) = horizon 0x7e.
for _slot in (39,78,79):tile_codes[_slot]=0x8d
for _slot in (59,92,93):tile_codes[_slot]=0x7e
# Each background bank already reserves 256 bytes before its tile data so
# its address is 0x100 modulo 512. Store existing ROM tables in that space.
bank_prefix_tables={
    'arcade_game_tiles':{'arcade_round_tunnels':cpu0[0x3168:0x3258],
                         'arcade_round_label':cpu0[0x3068:0x306f]},
    'arcade_title_tiles':{'arcade_round_rocks':cpu0[0x30f0:0x3168],
                          'arcade_round_monsters':cpu0[0x3258:0x32d0],
                          'arcade_fire_probability':cpu0[0x32d0:0x32df]},
    'arcade_tutorial_tiles':{'arcade_tile_codes':tile_codes,
                             'arcade_fruit_table':cpu1[0x1b57:0x1b9f],
                             'arcade_center_shaft':cpu0[0x190a:0x1928],
                             'arcade_hud_labels':cpu0[0x1445:0x144f],
                             'arcade_deflate_times':cpu0[0x32df:0x32ee]},
}
packed_tables={name:list(data) for tables in bank_prefix_tables.values() for name,data in tables.items()}
enemy_bounds=json.loads((out/'enemy-fragment-bounds.json').read_text())
enemy_guard_cells=enemy_bounds['max_existing_ram_cells'];assert len(enemy_guard_cells)==68
packed_tables['arcade_enemy_guard_cells']=enemy_guard_cells
def bank_prefix(bank):
    tables=bank_prefix_tables[bank];size=sum(map(len,tables.values()));assert size<=256
    result=f'.section .progmem.data.{bank},"a",@progbits\n.balign 512\n'
    for name,data in tables.items():
        result+=f'.global {name}\n.type {name},@object\n{name}:\n    .byte '+','.join(map(str,data))+f'\n.size {name},.-{name}\n'
    return result+f'.space {256-size}\n.global {bank}\n.type {bank},@object\n{bank}:\n'
palette=array_values(root/'data/graphics/graphics.inc','game_palette')
def rgb(v):return ((v&7)*255//7,((v>>3)&7)*255//7,((v>>6)&3)*255//3)
white=max(range(15),key=lambda n:sum(rgb(palette[n])))
# Preserve sky hue with the retained palette; dark native blue would map to black.
blue=min(range(15),key=lambda n:sum((a-b)**2 for a,b in zip(rgb(palette[n]),(0,0,255))))
def mask(code,x,y):return bool(chars[(code&127)*8+7-x]&(1<<y))
def pixel(tile,x,y):
    p=EXT_TO_STD[old[tile*32+y*4+x//2]]
    return (p>>(4*(x&1)))&15
tiles=[]
for depth in range(4):
    for code in codes:
        sky=code==0x7e or 0x8c<=code<=0x8f
        data=[]
        for y in range(8):
            for x in range(0,8,2):
                pair=[]
                for px in (x,x+1):
                    colour=blue if sky else pixel(5+17*depth,px,y)
                    if not sky and depth==2 and colour==13:colour=10
                    if not sky and mask(code,px,y):colour=0
                    pair.append(colour)
                data.append(STD_TO_EXT[pair[0]|(pair[1]<<4)])
        tiles.append(data)
for digit in range(10):
    tiles.append([STD_TO_EXT[(white if mask(0x10+digit,x,y) else 0)|((white if mask(0x10+digit,x+1,y) else 0)<<4)] for y in range(8) for x in range(0,8,2)])
actor_tiles=fast_to_standard(asm_symbol_values(root/'data/graphics/generated_assets.S','sprite_tiles'),EXT_TO_STD)
frames=array_values(root/'data/graphics/maps/spritemaps.inc','sprite_frames')
# Crisp 8x8 reserve-life Dig Dug HUD icon (facing right toward xN).
life_icon=(
    '..1111..',
    '.112222.',
    '.112020.',
    '.111111.',
    '.122221.',
    '..2222..',
    '.11..11.',
    '........',
)
def life_pixel(x,y):
    ch=life_icon[y][x]
    return white if ch=='1' else blue if ch=='2' else 0
tiles.append([STD_TO_EXT[life_pixel(x,y)|(life_pixel(x+1,y)<<4)] for y in range(8) for x in range(0,8,2)])
def times_pixel(x,y):return white if 2<=x<=5 and 2<=y<=5 and (x==y or x+y==7) else 0
tiles.append([STD_TO_EXT[times_pixel(x,y)|(times_pixel(x+1,y)<<4)] for y in range(8) for x in range(0,8,2)])
tiles.extend([[0]*32,[0]*32])
for code in (14,15):
    data=[]
    for y in range(8):
        for x in range(0,8,2):
            colours=[0 if mask(code,px,y) else pixel(5,px,y) for px in (x,x+1)]
            data.append(STD_TO_EXT[colours[0]|(colours[1]<<4)])
    tiles.append(data)
for code in range(0x1a,0x34):
    tiles.append([STD_TO_EXT[(white if mask(code,x,y) else 0)|((white if mask(code,x+1,y) else 0)<<4)] for y in range(8) for x in range(0,8,2)])
while len(tiles)<128:tiles.append([0]*32)
# Boot crosshatch slots 124/125 retained; slot 126 holds bright-yellow cursor arrow (VRAM 254).
# Native HUD blank/flag cells 122/123 and the black cell 127 remain intact.
for tile,vertical,horizontal in ((124,True,True),(125,False,True)):
    tiles[tile]=[STD_TO_EXT[(white if (vertical and x==0) or (horizontal and y==0) else 0)|
                          ((white if horizontal and y==0 else 0)<<4)]
                 for y in range(8) for x in range(0,8,2)]
menu_cursor=(
    '..1.....',
    '..11....',
    '..111...',
    '..1111..',
    '..111...',
    '..11....',
    '..1.....',
    '........',
)
tiles[126]=[STD_TO_EXT[(4 if menu_cursor[y][x]=='1' else 0)|((4 if menu_cursor[y][x+1]=='1' else 0)<<4)] for y in range(8) for x in range(0,8,2)]
# Depth-independent sky/blank cells have identical pixels and native codes.
# Canonicalize their terrain writes to depth0, using sixteen duplicate slots
# for stationary-rock quadrants composited over the retained soil textures.
rock_background_slots=[32,33,35,36,37,38,52,53,55,56,57,58,72,73,75,76]
for depth in range(4):
    for q,source in enumerate(frames[100*4:101*4]):
        data=[]
        for actor,background in zip(actor_tiles[source*32:(source+1)*32],tiles[depth*20+14]):
            background=EXT_TO_STD[background]
            a=(background&15) if (actor&15)==15 else (actor&15)
            b=(background>>4) if (actor>>4)==15 else (actor>>4)
            data.append(STD_TO_EXT[a|(b<<4)])
        tiles[rock_background_slots[depth*4+q]]=data
# Decode the original background3 silhouette in screen orientation. Its blue
# pixels are sky; the remaining pixels use our retained topsoil texture.
bg_gfx=(assets/'dd1.11').read_bytes();bg_clut=(assets/'136007.112').read_bytes()
def surface_pixel(x,y):
    rx,ry=y,7-x
    value=bg_gfx[3*16+(8 if rx<4 else 0)+ry];bit=7-(rx&3)
    pen=2*((value>>bit)&1)+((value>>(bit-4))&1)
    return blue if (bg_clut[pen]&15)==8 else pixel(5,x,y)
tiles[77]=[STD_TO_EXT[surface_pixel(x,y)|(surface_pixel(x+1,y)<<4)] for y in range(8) for x in range(0,8,2)]
# Decode authentic Namco round flowers directly from supplied sprite ROM + CLUTs
# into the six unused slots (39/59 small 8x16; 78/79/92/93 big 16x16) over sky blue.
sprite_rom=b''.join((assets/f'dd1.{n}').read_bytes() for n in (15,14,13,12))
sprite_clut=(assets/'136007.111').read_bytes();master=(assets/'136007.113').read_bytes()
def prom_rgb(v):return (33*(v&1)+71*((v>>1)&1)+151*((v>>2)&1),33*((v>>3)&1)+71*((v>>4)&1)+151*((v>>5)&1),71*((v>>6)&1)+151*((v>>7)&1))
def rom_spr_pen(sub,x,y):
    at=((y&8)<<1)+(((x&8)^8)<<2)+(7-(x&7))+2*(y&4)
    b=sprite_rom[sub*64+at]
    return int(bool(b&(8>>(y&3))))+2*int(bool(b&(128>>(y&3))))
def clut_map(clut):
    cols=[blue]
    for pen in range(1,4):
        idx=sprite_clut[clut*4+pen]&15
        target=prom_rgb(master[16+idx])
        cols.append(min(range(10),key=lambda n:sum((a-b)**2 for a,b in zip(rgb(palette[n]),target))))
    return cols
small_cols=clut_map(0x19)
def small_flower_px(x,y):
    if y>=14:return surface_pixel(x,y-8)
    return blue if y==0 else small_cols[rom_spr_pen(0x69,4+x,y+1)]
for slot,y0 in ((39,0),(59,8)):
    tiles[slot]=[STD_TO_EXT[small_flower_px(x,y0+y)|(small_flower_px(x+1,y0+y)<<4)] for y in range(8) for x in range(0,8,2)]
big_cols=clut_map(0x18)
big_fa_rows=(1,2,4,5,6,7,8,9,10,12)
big_fb_rows=(1,3,5,6)
def big_flower_px(x,y):
    if y>=14:return surface_pixel(x&7,y-8)
    if y<10:return big_cols[rom_spr_pen(0xfa,x,big_fa_rows[y])]
    return big_cols[rom_spr_pen(0xfb,x,big_fb_rows[y-10])]
for slot,x0,y0 in ((78,0,0),(79,8,0),(92,0,8),(93,8,8)):
    tiles[slot]=[STD_TO_EXT[big_flower_px(x0+x,y0+y)|(big_flower_px(x0+x+1,y0+y)<<4)] for y in range(8) for x in range(0,8,2)]
# Authentic 3-bank per-round soil palettes (Namco rev-2 CPU0 $049C / BG CLUTs 0..36).
# Bank 0 retains warm sand->gold->orange->rust; Bank 1 = grey/gold/amber; Bank 2 = sage/olive/moss/slate.
round_palettes=[]
for soil in ((0xb7,0x67,0x1e,0x15),(0xa4,0x65,0x2f,0x1e),(0xa4,0x5b,0x5a,0x52)):
    p=list(palette);p[12],p[13],p[10],p[14]=soil;round_palettes.extend(p)
packed_tables['arcade_round_palettes']=round_palettes
packed_tables['arcade_rock_background_tiles']=rock_background_slots
assert tiles[12]==[0]*32, 'Empty-tunnel fast fill requires game tile12 to be zero'
assert tiles[13]==[4]*32, 'Sky fast fill requires game tile13 to be uniform 4'
soil_fill_bytes=[]
for depth in range(4):
    t=tiles[depth*20+14]
    dom,c1,c2=t[0],t[5],t[11]
    expected=[c1 if i in (5,18,24,30) else c2 if i==11 else dom for i in range(32)]
    assert t==expected,(f'Soil tile {depth*20+14} does not match 5-speck template',t)
    soil_fill_bytes.extend((dom,c1,c2))
packed_tables['arcade_soil_fill_bytes']=soil_fill_bytes
asm='/* Generated native tunnel silhouettes, with intentionally retained soil art. */\n'+bank_prefix('arcade_game_tiles')
for data in tiles:asm+='    .byte '+','.join(str(b) for b in data)+'\n'
asm+='.size arcade_game_tiles,.-arcade_game_tiles\n'
# Static rendering of the original ten 32x32 logo sprites. Non-empty logo cells
# use pal[14] (LOGO_BG) for transparent background pixels so Phase 0 can set
# pal[14] = yellow ground and Title/Phase 1/Tutorial set pal[14] = black with
# zero duplicated logo tiles and identical title_tiles[0..109] indices.
logo_colours=[]
for pen in range(4):
    index=sprite_clut[11*4+pen]&15
    target=prom_rgb(master[16+index])
    logo_colours.append(0 if pen==0 or index==15 else min(range(15),key=lambda n:sum((a-b)**2 for a,b in zip(rgb(palette[n]),target))))
canvas=[[0]*224 for _ in range(288)]
for n in range(10):
    raw=0x86+n;code=(raw&0xc0)|((raw&0x3f)<<2)
    for q,sub in enumerate((code+2,code,code+3,code+1)):
        for y in range(16):
            for x in range(16):
                at=((y&8)<<1)+(((x&8)^8)<<2)+(7-(x&7))+2*(y&4)
                b=sprite_rom[sub*64+at];pen=bool(b&(8>>(y&3)))+2*bool(b&(128>>(y&3)))
                canvas[32+(n//5)*32+(q//2)*16+y][32+(n%5)*32+(q%2)*16+x]=logo_colours[pen]
def title_text(col,row,text):
    for n,ch in enumerate(text):
        code=0x10+ord(ch)-48 if ch.isdigit() else 0x1a+ord(ch)-65 if ch.isupper() else 127
        for y in range(8):
            for x in range(8):canvas[row*8+y][(col+n)*8+x]=white if mask(code,x,y) else 0
title_text(0,1,'1UP');title_text(14,1,'HI');title_text(8,1,'00')
title_text(11,14,'LOCAL 1P');title_text(11,16,'LOCAL 2P');title_text(11,18,'UZENET');title_text(6,23,'NAMCO ARCADE 1982')
title_tiles=[];title_map=[]
def intern(pixels):
    packed=[STD_TO_EXT[pixels[y*8+x]|(pixels[y*8+x+1]<<4)] for y in range(8) for x in range(0,8,2)]
    if packed not in title_tiles:title_tiles.append(packed)
    return title_tiles.index(packed)
intern([0]*64)
for row in range(36):
    for col in range(28):
        cell=[canvas[row*8+y][col*8+x] for y in range(8) for x in range(8)]
        if 6<=row<12 and 4<=col<24 and any(cell):
            cell=[14 if p==0 else p for p in cell]
        title_map.append(intern(cell))
title_digits=[intern([white if mask(0x10+d,x,y) else 0 for y in range(8) for x in range(8)]) for d in range(10)]
assert len(title_tiles)==110,len(title_tiles)
title_unique=len(title_tiles)
if not (out/'entrance-rom-trace.json').exists() and not (out/'entrance-rom-trace.json.gz').exists():
    subprocess.run([sys.executable,str(root/'arcade/tools/probe_entrance_rom.py')],check=True)
entrance=build_entrance(root,title_tiles,palette,STD_TO_EXT)
# Crisp bright-yellow right-pointing cursor arrow at title tile 118 (VRAM 246).
cursor_icon=(
    '..1.....',
    '..11....',
    '..111...',
    '..1111..',
    '..111...',
    '..11....',
    '..1.....',
    '........',
)
title_tiles.append([STD_TO_EXT[(4 if cursor_icon[y][x]=='1' else 0)|((4 if cursor_icon[y][x+1]=='1' else 0)<<4)] for y in range(8) for x in range(0,8,2)])
assert len(title_tiles)==119,len(title_tiles)
packed_tables['arcade_title_digits']=title_digits
score_table=list(cpu0[0x302b:0x3068]);packed_tables['arcade_score_table']=score_table
entrance_logo=[title_map[row*28+col] for row in range(6,12) for col in range(4,24)]
packed_tables['arcade_logo_tiles']=entrance_logo
entrance_init_sprites=list(entrance['initial_sprites'])
packed_tables['arcade_entrance_initial_sprites']=entrance_init_sprites
# Strip DIG DUG logo from title_runs (ArcadeTitleInit stamps arcade_logo_tiles directly).
title_runs=[]
for idx,tile in enumerate(title_map):
    row,col=divmod(idx,28)
    v=0 if (6<=row<12 and 4<=col<24) else tile
    if title_runs and title_runs[-1]==v and title_runs[-2]<255:title_runs[-2]+=1
    else:title_runs.extend((1,v))
packed_tables['arcade_title_runs']=title_runs
entrance_pal=list(entrance['entrance_palette']);packed_tables['arcade_entrance_palette']=entrance_pal
intro_black_pal=list(entrance['intro_black_palette']);packed_tables['arcade_intro_black_palette']=intro_black_pal
entrance_bot_mask=list(entrance['bot_mask']);packed_tables['arcade_entrance_bot_mask']=entrance_bot_mask
entrance_offsets=list(entrance['offsets']);packed_tables['arcade_entrance_offsets']=entrance_offsets
entrance_pairs=list(entrance['pairs']);packed_tables['arcade_entrance_pairs']=entrance_pairs
bank_prefix_tables['arcade_entrance_bot_tiles']={
    'arcade_score_table':score_table,
    'arcade_logo_tiles':entrance_logo,
    'arcade_entrance_initial_sprites':entrance_init_sprites,
}
# Place compact PROGMEM tables in existing alignment gaps: arcade_title_runs
# fills the gap before PaletteStandardToExtendedTable (.uzepgmorigin), and
# entrance_patterns + tutorial_events_v2 pack cleanly before arcade_game_tiles.
pre_bank_asm='.section .uzepgmorigin,"a",@progbits\n.global arcade_title_runs\n.type arcade_title_runs,@object\narcade_title_runs:\n    .byte '+','.join(map(str,title_runs))+'\n.size arcade_title_runs,.-arcade_title_runs\n'
pre_bank_asm+='.section .text.rodata.arcade_entrance_patterns,"a",@progbits\n.balign 2\n.global arcade_entrance_patterns\n.type arcade_entrance_patterns,@object\narcade_entrance_patterns:\n    .byte '+','.join(map(str,entrance['patterns']))+'\n.balign 2\n.size arcade_entrance_patterns,.-arcade_entrance_patterns\n'
asm=pre_bank_asm+asm
asm+='\n'+bank_prefix('arcade_title_tiles')
for data in title_tiles:asm+='    .byte '+','.join(str(b) for b in data)+'\n'
asm+='.size arcade_title_tiles,.-arcade_title_tiles\n'
title_tail_capacity=(-(256+len(title_tiles)*32))%512
bot_tail_capacity=(-(256+len(entrance['bot_tiles'])*32))%512
if not (out/'tutorial-rom-trace.json').exists() and not (out/'tutorial-rom-trace.json.gz').exists():
    subprocess.run([sys.executable,str(root/'arcade/tools/build_tutorial_reference.py')],check=True)
tutorial=build_tutorial(root,palette,STD_TO_EXT,lambda data:standard_to_fast(data,STD_TO_EXT))
tut_bot_runs=list(tutorial['bot_initial_runs']);packed_tables['arcade_tutorial_init_runs_v2']=tut_bot_runs
assert len(entrance_pal)+len(intro_black_pal)<=title_tail_capacity,(len(entrance_pal),len(intro_black_pal),title_tail_capacity)
asm+='.global arcade_entrance_palette\n.type arcade_entrance_palette,@object\narcade_entrance_palette:\n    .byte '+','.join(map(str,entrance_pal))+'\n.size arcade_entrance_palette,.-arcade_entrance_palette\n'
asm+='.global arcade_intro_black_palette\n.type arcade_intro_black_palette,@object\narcade_intro_black_palette:\n    .byte '+','.join(map(str,intro_black_pal))+'\n.size arcade_intro_black_palette,.-arcade_intro_black_palette\n'
asm+='\n'+bank_prefix('arcade_entrance_bot_tiles')
for data in entrance['bot_tiles']:asm+='    .byte '+','.join(str(b) for b in data)+'\n'
asm+='.size arcade_entrance_bot_tiles,.-arcade_entrance_bot_tiles\n'
assert len(entrance['stream'])+len(entrance_bot_mask)<=bot_tail_capacity,(len(entrance['stream']),len(entrance_bot_mask),bot_tail_capacity)
asm+='.global arcade_entrance_stream\n.type arcade_entrance_stream,@object\narcade_entrance_stream:\n    .byte '+','.join(map(str,entrance['stream']))+'\n.size arcade_entrance_stream,.-arcade_entrance_stream\n'
asm+='.global arcade_entrance_bot_mask\n.type arcade_entrance_bot_mask,@object\narcade_entrance_bot_mask:\n    .byte '+','.join(map(str,entrance_bot_mask))+'\n.size arcade_entrance_bot_mask,.-arcade_entrance_bot_mask\n'
(out/'game_tiles.s').write_text(asm)
tutorial_score_bytes=len(tutorial['score_tiles'])
fruit_popup=build_fruit_popup(root,palette,lambda data:standard_to_fast(data,STD_TO_EXT),tutorial)
# The game bank also has 256 bytes of existing tail alignment space.
packed_tables['arcade_fruit_score_quads']=fruit_popup['quad_indices']
assert len(fruit_popup['quad_indices'])<=256
marker='.size arcade_game_tiles,.-arcade_game_tiles\n'
asm=asm.replace(marker,marker+'.global arcade_fruit_score_quads\n.type arcade_fruit_score_quads,@object\narcade_fruit_score_quads:\n    .byte '+','.join(map(str,fruit_popup['quad_indices']))+'\n.size arcade_fruit_score_quads,.-arcade_fruit_score_quads\n')
asm=asm.replace(marker,marker+'.global arcade_rock_background_tiles\n.type arcade_rock_background_tiles,@object\narcade_rock_background_tiles:\n    .byte '+','.join(map(str,rock_background_slots))+'\n.size arcade_rock_background_tiles,.-arcade_rock_background_tiles\n')
asm=asm.replace(marker,marker+'.global arcade_enemy_guard_cells\n.type arcade_enemy_guard_cells,@object\narcade_enemy_guard_cells:\n    .byte '+','.join(map(str,enemy_guard_cells))+'\n.size arcade_enemy_guard_cells,.-arcade_enemy_guard_cells\n')
asm=asm.replace(marker,marker+'.global arcade_soil_fill_bytes\n.type arcade_soil_fill_bytes,@object\narcade_soil_fill_bytes:\n    .byte '+','.join(map(str,soil_fill_bytes))+'\n.size arcade_soil_fill_bytes,.-arcade_soil_fill_bytes\n')
asm=asm.replace(marker,marker+'.global arcade_round_palettes\n.type arcade_round_palettes,@object\narcade_round_palettes:\n    .byte '+','.join(map(str,round_palettes))+'\n.size arcade_round_palettes,.-arcade_round_palettes\n')
asm=asm.replace(marker,marker+'.global arcade_tutorial_init_runs_v2\n.type arcade_tutorial_init_runs_v2,@object\narcade_tutorial_init_runs_v2:\n    .byte '+','.join(map(str,tut_bot_runs))+'\n.size arcade_tutorial_init_runs_v2,.-arcade_tutorial_init_runs_v2\n')
monster_popup=append_words(root,palette,lambda data:standard_to_fast(data,STD_TO_EXT),tutorial,[(code,0x47) for code in range(0x39,0x40)],10,crop_y=0,height=16,opaque_black=True)
rock_popup=append_words(root,palette,lambda data:standard_to_fast(data,STD_TO_EXT),tutorial,[(code,0x47) for code in range(0x40,0x47)],10,crop_y=0,height=16,opaque_black=True)
# Prefix codes $39..$46 share the same $47 trailing word.
monster_popup['quad_indices']+=rock_popup['quad_indices']
asm+='\n'+bank_prefix('arcade_tutorial_tiles')
for data in tutorial['tiles']:asm+='    .byte '+','.join(str(b) for b in data)+'\n'
asm+='.size arcade_tutorial_tiles,.-arcade_tutorial_tiles\n'
tut_tail_capacity=(-(256+len(tutorial['tiles'])*32))%512
assert len(entrance_offsets)+len(title_digits)<=tut_tail_capacity,(len(entrance_offsets),len(title_digits),tut_tail_capacity)
asm+='.global arcade_entrance_offsets\n.type arcade_entrance_offsets,@object\narcade_entrance_offsets:\n    .byte '+','.join(map(str,entrance_offsets))+'\n.size arcade_entrance_offsets,.-arcade_entrance_offsets\n'
asm+='.global arcade_title_digits\n.type arcade_title_digits,@object\narcade_title_digits:\n    .byte '+','.join(map(str,title_digits))+'\n.size arcade_title_digits,.-arcade_title_digits\n'
packed_tables['arcade_entrance_patterns']=entrance['patterns']
packed_tables['arcade_entrance_stream']=entrance['stream']
packed_tables['arcade_tutorial_events_v2']=tutorial['events']
asm='.section .progmem.data.arcade_tutorial_events_v2,"a",@progbits\n.global arcade_tutorial_events_v2\n.type arcade_tutorial_events_v2,@object\narcade_tutorial_events_v2:\n    .byte '+','.join(map(str,tutorial['events']))+'\n.size arcade_tutorial_events_v2,.-arcade_tutorial_events_v2\n'+asm
asm+='.section .uzepgmorigin,"a",@progbits\n.global arcade_entrance_pairs\n.type arcade_entrance_pairs,@object\narcade_entrance_pairs:\n    .byte '+','.join(map(str,entrance_pairs))+'\n.size arcade_entrance_pairs,.-arcade_entrance_pairs\n'

(out/'game_tiles.s').write_text(asm)
frames=array_values(root/'data/graphics/maps/spritemaps.inc','sprite_frames')
# Arcade rendering uses the four cardinal player sets. Keep the existing
# frame IDs, but omit source tiles only referenced by the unused wall sets.
# Walking0/1 and digging2/3 are distinct. Keep the old atlas order stable
# for assembly enemy timing guards, then append the restored digging tiles.
dig_frames=(2,3,28,29,54,55,67,68)
used_frames=list(range(13))+list(range(26,39))+list(range(52,128))
# Native fruit word sprites replace the last use of the old digit sprites.
used_tiles=set(range(166,172))
for frame in used_frames:
    if frame in dig_frames:continue
    at=frame*4 if frame<116 else 116*4+(frame-116)*9
    used_tiles.update(frames[at:at+(4 if frame<116 else 9)])
used_tiles.discard(255)
used_tiles=sorted(used_tiles)
extra=sorted({tile for f in dig_frames for tile in frames[f*4:f*4+4]}-set(used_tiles)-{255})
used_tiles+=extra
remap={tile:n for n,tile in enumerate(used_tiles)}
assert all(remap[tile]==remap[166]+tile-166 for tile in range(166,172))
turbo=(root/'kernel_local/blitter_turbo.s').read_text()
assert turbo.count('subi r23, 166')==1
# Keep exact odd-X tutorial/fire support with a compact generic pixel
# fallback. Ordinary even-X game sprites retain the original pair spans.
a=turbo.index('.L_general_dispatch:');b=turbo.index('.L_forward_span:')
turbo=turbo[:a]+(root/'kernel_local/blitter_odd.inc').read_text()+'\n'+turbo[b:]
a=turbo.index('    .section .progmem.data,');b=turbo.index('    .global BlitCodeFlipTable',a)
turbo=turbo[:a]+'    .section .progmem.data,\"a\",@progbits\n    .balign 256, 0\n'+turbo[b:]
(out/'game_blitter_turbo.s').write_text(turbo.replace('subi r23, 166',f'subi r23, {remap[166]}'))
mapped_frames=[remap.get(tile,255) for tile in frames]
# CPU0 $2BCF/$2BF8/$2C13 uses six distinct flame codes2C..31, CLUT5.
# Decode full-height ROM sprites. Reuse the12 legacy flame-only atlas slots
# and append11 more; every non-flame tile index stays fixed.
flame_atlas={'score_tiles':[]}
flame=append_words(root,palette,lambda data:standard_to_fast(data,STD_TO_EXT),flame_atlas,[(code,) for code in range(0x2c,0x32)],5,crop_y=0,height=16)
flame_slots=sorted({mapped_frames[f*4+q] for f in range(104,116) for q in range(4)}-{255})
assert len(flame_slots)==12
assert not set(flame_slots)&{mapped_frames[(f*4 if f<116 else 116*4+(f-116)*9)+q] for f in used_frames if not 104<=f<116 for q in range(4 if f<116 else 9)}
flame_tiles=[flame_atlas['score_tiles'][n:n+32] for n in range(0,len(flame_atlas['score_tiles']),32)]
flame_slots+=list(range(len(used_tiles),len(used_tiles)+len(flame_tiles)-len(flame_slots)))
assert len(flame_slots)==len(flame_tiles)==23
for n in range(6):
    quad=[255 if v==255 else flame_slots[v] for v in flame['quad_indices'][n*4:n*4+4]]
    mapped_frames[(110+n)*4:(111+n)*4]=quad
    mapped_frames[(104+n)*4:(105+n)*4]=[quad[1],quad[0],quad[3],quad[2]]
# The same asset bytes feed the linked atlas and packrom dependency payload.
(out/'flame-assets.bin').write_bytes(bytes(flame_atlas['score_tiles']))

(out/'game_sprite_frames.inc').write_text('/* Arcade-only atlas; frame IDs and pixels retained. */\nconst uint8_t sprite_frames[] PROGMEM={'+','.join(map(str,mapped_frames))+'};\n#define ARCADE_HOSE_BASE '+str(remap[166])+'u\n')
sprite_asm='/* Retained packed actor art; unused source tiles omitted. */\n'
for symbol in ('sprite_tiles','bonus_sprite_tiles'):
    values=asm_symbol_values(root/'data/graphics/generated_assets.S',symbol)
    if symbol=='sprite_tiles':
        values=[v for tile in used_tiles for v in values[tile*32:tile*32+32]]
        for slot,data in zip(flame_slots,flame_tiles):
            if slot*32==len(values):values+=data
            else:values[slot*32:slot*32+32]=data
        assert hashlib.sha256(bytes(values[80*32:114*32])).hexdigest()==enemy_bounds['source_sha256'],'Enemy art changed: remeasure fragment bounds before enabling the guard table'
        # Source bounds in even pixel pairs on each axis. A destination cell
        # entirely outside these bounds cannot change any background pixel.
        pair_bounds=[]
        for tile in range(80,114):
            pairs=[(i%4,i//8) for i,v in enumerate(values[tile*32:(tile+1)*32]) if v!=255]
            xs,ys=zip(*pairs) if pairs else ((0,3),(0,3))
            pair_bounds.append(min(xs)|(max(xs)<<2)|(min(ys)<<4)|(max(ys)<<6))
    if symbol=='bonus_sprite_tiles':
        text_base=len(values)//32
        for letter in 'ADEGMORVY':
            code=0x1a+ord(letter)-ord('A')
            values += list(standard_to_fast(bytes([(white if mask(code,x,y) else 15)|((white if mask(code,x+1,y) else 15)<<4) for y in range(8) for x in range(0,8,2)]),STD_TO_EXT))
        tutorial_score_base=len(values)//32;values+=list(tutorial['score_tiles'])
    sprite_asm+=f'.section .progmem.data.arcade_{symbol},"a",@progbits\n.balign 32\n.global {symbol}\n.type {symbol},@object\n{symbol}:\n'
    for n in range(0,len(values),32):sprite_asm+='    .byte '+','.join(str(v) for v in values[n:n+32])+'\n'
    sprite_asm+=f'.size {symbol},.-{symbol}\n'
name='arcade_enemy_pair_bounds'
packed_tables[name]=pair_bounds
assert len(fruit_popup['quad_indices'])+len(rock_background_slots)+len(enemy_guard_cells)+len(soil_fill_bytes)+len(round_palettes)+len(tut_bot_runs)+len(pair_bounds)<=256
asm=asm.replace(marker,marker+f'.global {name}\n.type {name},@object\n{name}:\n    .byte '
                +','.join(map(str,pair_bounds))+f'\n.size {name},.-{name}\n')
(out/'game_tiles.s').write_text(asm)
(out/'game_sprite_assets.s').write_text(sprite_asm)
def carray(name,data):
    declaration=f'static const uint8_t {name}[] PROGMEM={{'+','.join(str(b) for b in data)+'};\n'
    if name not in packed_tables:return declaration
    assert list(data)==packed_tables[name]
    return '#ifdef DD_GAME_HOST\n'+declaration+f'#else\nextern const uint8_t {name}[] PROGMEM;\n#endif\n'
include='/* Generated from supplied Namco revision-2 ROMs. */\n'
include+=f'#define ARCADE_TEXT_BASE {text_base}u\n'
include+=f'#define ARCADE_TUTORIAL_SCORE_BASE {tutorial_score_base}u\n#define ARCADE_TUTORIAL_SCORE_COUNT {len(tutorial["score_pairs"])//2}u\n#define ARCADE_TUTORIAL_TILE_COUNT {len(tutorial["tiles"])}u\n'
for name in ('initial_runs','initial_sprites','events','score_pairs','score_quad_masks','score_quad_indices','mapping'):
    include+=carray('arcade_tutorial_'+name,tutorial[name])
include+='extern const char arcade_tutorial_tiles[];\n'
include+=carray('arcade_title_runs',title_runs)
include+=carray('arcade_title_digits',title_digits)
include+=carray('arcade_fruit_score_quads',fruit_popup['quad_indices'])
include+=carray('arcade_rock_background_tiles',rock_background_slots)
include+=carray('arcade_enemy_guard_cells',enemy_guard_cells)
include+=carray('arcade_soil_fill_bytes',soil_fill_bytes)
include+=carray('arcade_round_palettes',round_palettes)
include+=carray('arcade_monster_score_quads',monster_popup['quad_indices'])
for name in ('initial_runs','initial_sprites','patterns','offsets','stream','mapping','decor'):
    include+=carray('arcade_entrance_'+name,entrance[name])
include+=carray('arcade_entrance_logo',entrance_logo)
include+=carray('arcade_demo_scripts',cpu1[0x15e3:0x166d+378])
include+='extern const char arcade_title_tiles[];\n'
include+=carray('arcade_terrain_codes',codes)
include+=carray('arcade_tile_codes',tile_codes)
include+=carray('arcade_fruit_table',cpu1[0x1b57:0x1b9f])
include+=carray('arcade_hud_labels',cpu0[0x1445:0x144f])
include+=carray('arcade_round_label',cpu0[0x3068:0x306f])
high=cpu1[0x1ede+12:0x1ede+15]
high_value=sum(((b>>4)*10+(b&15))*100**i for i,b in enumerate(reversed(high)))
include+=f'#define ARCADE_INITIAL_HIGH_SCORE {high_value//10}UL\n'
include+=carray('arcade_round_tunnels',cpu0[0x3168:0x3258])
include+=carray('arcade_round_rocks',cpu0[0x30f0:0x3168])
include+=carray('arcade_round_monsters',cpu0[0x3258:0x32d0])
include+=carray('arcade_center_shaft',cpu0[0x190a:0x1928])
include+=carray('arcade_enemy_difficulty',cpu1[0x1bfe:0x1dbe])
include+=carray('arcade_fire_probability',cpu0[0x32d0:0x32df])
include+=carray('arcade_deflate_times',cpu0[0x32df:0x32ee])
include+=carray('arcade_score_table',cpu0[0x302b:0x3068])
include+=f'#define ARCADE_ENEMY_DOWN_BONUS {cpu0[0x32ee]}u\n'
include+='extern const char arcade_game_tiles[];\n'
num=16000*1820*262;den=264*28636360;g=math.gcd(num,den)
include+=f'#define ARCADE_GAME_TICK_NUM {num//g}UL\n#define ARCADE_GAME_TICK_DEN {den//g}UL\n'
(out/'game_assets.inc').write_text(include)
(out/'game-assets.json').write_text(json.dumps({'terrain_codes':codes,'terrain_tiles':80,'hud_digit_tiles':10,'round_layouts':15,'tick_ratio':[num//g,den//g],'soil_art':'retained port textures','masks':'original dd1.9','title_unique_tiles':title_unique,'title_logo':'original sprite codes 0x86..0x8f, CLUT 11, baked into background; nearest retained palette colours','demo_script_rom_range':['0x15e3','0x17e7'],'demo_script_bytes':516,'demo_script_offsets':[0,138],'demo_valid_commands':[46,49]},indent=2)+'\n')
print('Arcade game assets: 80 terrain states, 10 HUD digits, 15 original round layouts')
print(f'Tutorial: {len(tutorial["tiles"])} background tiles, {len(tutorial["events"])} event bytes, {len(tutorial["score_tiles"])} popup bytes, {tutorial["duration"]} native ticks')
meta=json.loads((out/'game-assets.json').read_text());meta.update(sprite_tiles=len(used_tiles)+11,sprite_source_indices=[None if n in flame_slots else v for n,v in enumerate(used_tiles)]+[None]*11,used_actor_frames=used_frames,title_bank_bytes=len(title_tiles)*32,entrance_bot_bank_bytes=len(entrance['bot_tiles'])*32,entrance_patterns=entrance['pattern_count'],entrance_pattern_bytes=len(entrance['patterns']),entrance_offset_bytes=len(entrance['offsets']),entrance_stream_bytes=len(entrance['stream']),entrance_pair_bytes=len(entrance['pairs']),entrance_native_ticks=entrance['duration'],tutorial_tiles=len(tutorial['tiles']),tutorial_popup_bytes=tutorial_score_bytes,fruit_popup_added_bytes=fruit_popup['added_tiles']*32,popup_atlas_bytes=len(tutorial['score_tiles']),tutorial_event_bytes=len(tutorial['events']),tutorial_event_frames=tutorial['event_frames'],tutorial_native_ticks=tutorial['duration'])
meta['bank_tail_tables']={'arcade_game_tiles':{'arcade_fruit_score_quads':len(fruit_popup['quad_indices']),'arcade_rock_background_tiles':16,'arcade_enemy_guard_cells':68,'arcade_soil_fill_bytes':12,'arcade_round_palettes':45,'arcade_tutorial_init_runs_v2':len(tut_bot_runs),'arcade_enemy_pair_bounds':34},'arcade_title_tiles':{'arcade_entrance_palette':len(entrance_pal),'arcade_intro_black_palette':len(intro_black_pal)},'arcade_entrance_bot_tiles':{'arcade_entrance_stream':len(entrance['stream']),'arcade_entrance_bot_mask':len(entrance_bot_mask)},'arcade_tutorial_tiles':{'arcade_entrance_offsets':len(entrance_offsets),'arcade_title_digits':len(title_digits)}}
meta['bank_prefix_tables']={bank:{name:len(data) for name,data in tables.items()} for bank,tables in bank_prefix_tables.items()}
meta['native_flames']={'codes':list(range(44,50)),'clut':5,'atlas_slots':flame_slots,'quad_indices':flame['quad_indices'],'payload':'flame-assets.bin','payload_bytes':len(flame_atlas['score_tiles'])}
meta['stationary_rock_background_slots']=rock_background_slots
meta['monster_popup_added_bytes']=monster_popup['added_tiles']*32
meta['rock_popup_added_bytes']=rock_popup['added_tiles']*32
(out/'game-assets.json').write_text(json.dumps(meta,indent=2)+'\n')
