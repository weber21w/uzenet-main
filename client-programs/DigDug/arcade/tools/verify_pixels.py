#!/usr/bin/env python3
"""Independent packed-pixel reference for captured full-world compositor output."""
from pathlib import Path
import json,sys,argparse,subprocess,hashlib
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
parser=argparse.ArgumentParser();parser.add_argument('--game',action='store_true');parser.add_argument('--current-build',action='store_true');parser.add_argument('--elf',type=Path);parser.add_argument('--height',type=int,default=200);parser.add_argument('--ram-tiles',type=int,default=56);args=parser.parse_args()
if args.current_build and not args.game:parser.error('--current-build requires --game')
from validate_graphics_contract import asm_symbol_values
from validate_mode13_blitter import reference
from validate_mode13_blitter import EXT_TO_STD
from blitter_runner import fast_to_standard
game_rom=asm_symbol_values(root/'arcade/generated/game_tiles.s','arcade_game_tiles') if args.game else asm_symbol_values(root/'data/graphics/generated_assets.S','game_tiles')
title_rom=asm_symbol_values(root/'arcade/generated/game_tiles.s','arcade_title_tiles') if args.game else None
tutorial_rom=asm_symbol_values(root/'arcade/generated/game_tiles.s','arcade_tutorial_tiles') if args.game else None
actor_file=root/('arcade/generated/game_sprite_assets.s' if args.game else 'data/graphics/generated_assets.S')
source=fast_to_standard(asm_symbol_values(actor_file,'sprite_tiles'),EXT_TO_STD)
bonus=fast_to_standard(asm_symbol_values(actor_file,'bonus_sprite_tiles'),EXT_TO_STD)
build=args.elf.resolve().parent if args.elf else root/('arcade/game-default' if args.game else 'arcade/default')
elf=args.elf or root/'arcade/game-default/DIGDUG-arcade-game.elf'
paths=sorted(build.glob('world-*.json'));assert paths
prefixes=[]
signature={}
if args.current_build:
    elf_sha=hashlib.sha256(elf.read_bytes()).hexdigest()
    listing=subprocess.check_output(['avr-nm','-n',str(elf)],text=True)
    for line in listing.splitlines():
        columns=line.split()
        if len(columns)==3 and columns[2] in ('__data_load_end','ArcadeFrame','ArcadeRoundClear'):signature[columns[2]]=int(columns[0],16)
    assert len(signature)==3
from native_scene_oracle import SceneOracle
oracle=None
checked=0
for path in paths:
    state=json.loads(path.read_text(encoding='utf-8-sig'))
    if signature and (state.get('elf_sha256')!=elf_sha or any(state['symbols'].get(k)!=v for k,v in signature.items())):continue
    checked+=1
    m=state['values']*2;s={k:v-0x800000 for k,v in state['symbols'].items()}
    title=args.game and 'arcade_title_tiles' in s and m[s['arcade_intro']]&128
    tutorial=args.game and 'arcade_tutorial_tiles' in s and m[s['arcade_intro']]&32
    entrance=args.game and m[s['arcade_intro']]&16
    if args.game:
        bank=m[s['tile_table_lo']]+256*m[s['tile_table_hi']]
        assert bank==state['symbols']['arcade_title_tiles' if title or entrance else 'arcade_tutorial_tiles' if tutorial else 'arcade_game_tiles'],(path.name,'wrong renderer background bank')
    rom=title_rom if title or entrance else tutorial_rom if tutorial else game_rom
    camera=m[s['arcade_camera_y']];limit=m[2047];count=m[s['free_tile_index']]
    if 'ArcadeBlitTile' in state['symbols']:
        if oracle is None:oracle=SceneOracle()
        desc=oracle.descriptors(state['values'],state['symbols']);limit=len(desc)//4
    else:desc=m[s['sprites']:s['sprites']+limit*4]
    fixed='render_hud_line' in state['symbols'] and m[s['arcade_render_scene']]&1
    scrolling="dd_scrolling_hud" in state["symbols"]
    height=args.height-(max(0,16-camera) if fixed and scrolling else (8 if fixed else 0))
    if fixed and scrolling:camera=max(16,camera)
    assert 0<=camera<=(88 if fixed else 80) and 0<=count<=args.ram_tiles
    actual={}
    for n in range(count):
        at=s['ram_tiles_restore']+n*3;pos=m[at]+m[at+1]*256-s['vram'];assert 0<=pos<1008
        assert pos not in actual
        actual[pos]=m[s['ram_tiles']+n*32:s['ram_tiles']+(n+1)*32]
    expected={};matching=[0] if not actual else []
    for n in range(limit):
        x,lo,index,flags=desc[n*4:(n+1)*4]
        if args.game and flags&128:
            y=lo+(256 if index&128 else 0);pos=(y//8)*28+x//8
            assert m[s['vram']+pos]==128+(index&127),(path.name,'ROM overlay not mapped',n)
            if actual.keys()==expected.keys() and all(list(value)==actual[pos] for pos,value in expected.items()):matching.append(n+1)
            continue
        y=lo+(256 if flags&8 else 0)
        if x<224 and y<288 and y+8>camera and y<camera+height:
            bank=bonus if flags>>6==1 else source;pixels=bytes(bank[index*32:(index+1)*32]);assert len(pixels)==32
            # Derive the potentially occupied destination rectangle directly
            # from decoded pixels, independently of the packed bounds table.
            bounds=None
            if 'arcade_enemy_pair_bounds' in s and 80<=index<114 and not (flags&194) and (x|y)&6 and not ((x|y)&1):
                ink=[(x+(7-px if flags&1 else px),y+py) for py in range(8) for px in range(8)
                     if ((pixels[py*4+px//2]>>(4*(px&1)))&15)!=15]
                if ink:
                    xs,ys=zip(*ink)
                    bounds=(min(xs)//8,max(xs)//8,min(ys)//8,max(ys)//8)
            for ty in range(2 if y&7 else 1):
                row=(y//8+ty)*8
                if row+8<=camera or row>=camera+height or row>=288:continue
                for tx in range(2 if x&7 else 1):
                    if x//8+tx>=28:continue
                    if bounds and not (bounds[0]<=x//8+tx<=bounds[1] and bounds[2]<=row//8<=bounds[3]):continue
                    pos=(y//8+ty)*28+x//8+tx
                    if pos not in expected and len(expected)>=args.ram_tiles:continue
                    tile=m[s['vram']+pos]-128;assert 0<=tile<128,(path.name,pos,tile,count,camera)
                    before=expected.get(pos,bytearray(rom[tile*32:(tile+1)*32]))
                    expected[pos]=reference(pixels,before,x&7,y&7,tx,ty,bool(flags&1),bool(flags&2))
        if actual.keys()==expected.keys() and all(list(value)==actual[pos] for pos,value in expected.items()):matching.append(n+1)
    assert matching,(path.name,count,limit)
    # The prototype camera fixtures are a bounded calibration scene. Gameplay
    # shares blanking with native logic and deliberately admits source prefixes.
    if not args.game and 'camera' in path.name: assert limit in matching,(path.name,'calibration scene lost source tiles',matching,limit)
    # Isolated native rock-word fixtures must admit the entire popup pair.
    if args.game and 'cuex-rock-popup-' in path.name:assert limit in matching,(path.name,'rock popup lost source tiles',matching,limit)
    if args.game and 'cuex-gameover-' in path.name:assert limit in matching,(path.name,'isolated Game Over lost source tiles',matching,limit)
    prefixes.append(max(matching))
    assert all(m[s['vram']+pos]>=128 for pos in range(56 if fixed else 0,952 if 'arcade_scene_spill' in s and fixed else 1008)),'background not restored'
assert checked
if oracle:oracle.close()
print(f'World pixels: PASS ({checked} linked AVR captures'+(' matching current build' if signature else '')+f', exact source prefixes, world rows through 287, {args.ram_tiles}-cell bound; prefix {min(prefixes)}..{max(prefixes)})')
