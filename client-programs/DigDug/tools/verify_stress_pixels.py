#!/usr/bin/env python3
"""Compare actual linked-emulator dense compositor output to pixel reference."""
from pathlib import Path
import json,re
from build_graphics_inc import extract_values,build_bonus_sprites
from validate_graphics_contract import asm_symbol_values,array_values
from mode13_sprite_atlas import build_corrected_sprite_tiles
from validate_mode13_blitter import reference

root=Path(__file__).resolve().parents[1]
source,_,_=build_corrected_sprite_tiles(root/'data/graphics',extract_values(root/'data/graphics/ddsprites.inc','sprite_tiles'))
rom=asm_symbol_values(root/'data/graphics/generated_assets.S','game_tiles')
layouts=['aligned50','fragmented50']
if (root/'default/pixels-aligned50bonus.json').exists(): layouts.append('aligned50bonus')
if (root/'default/pixels-pumping.json').exists(): layouts.append('pumping')
crowds=sorted((root/'default').glob('pixels-crowded-frame*-sample*.json'))
late_actors=sorted((root/'default').glob('pixels-largeactor*-frame*-sample*.json'))
if crowds: layouts += [path.stem.removeprefix('pixels-') for path in crowds]
elif (root/'default/pixels-crowded.json').exists(): layouts.append('crowded')
layouts += [path.stem.removeprefix('pixels-') for path in late_actors]
crowd_prefixes=[]
late_prefixes=[]
producer=json.loads((root/'default/crowd-producer-reference.json').read_text()) if crowds else None
actor_frames=array_values(root/'data/graphics/maps/spritemaps.inc','sprite_frames')
actor_flags=array_values(root/'data/graphics/maps/generated.inc','sprite_frame_flags')
bonus_source=build_bonus_sprites(root/'data/graphics')
for layout in layouts:
    snapshot=json.loads((root/f'default/pixels-{layout}.json').read_text(encoding='utf-8-sig'))
    memory=snapshot['values']
    assert not snapshot.get('interrupts_suppressed',False), 'isolated profiling is not a video validation'
    symbols={name:address-0x800000 for name,address in snapshot['symbols'].items()}
    expected={}
    count=memory[symbols['free_tile_index']]
    actual={}
    for n in range(count):
        record=symbols['ram_tiles_restore']+n*3
        pos=memory[record]+(memory[record+1]<<8)-symbols['vram']
        assert 0<=pos<780
        actual[pos]=memory[symbols['ram_tiles']+n*32:symbols['ram_tiles']+(n+1)*32]
    is_crowd=layout.startswith(('crowded','largeactor'))
    limit=memory[2047] if layout=='pumping' or is_crowd else 54 if layout=='aligned50bonus' else 50 if layout=='aligned50' else 13
    if is_crowd:
        descriptors=[memory[symbols['sprites']+n*4:symbols['sprites']+n*4+4] for n in range(limit)]
        sample=int(re.search(r'sample(\d+)$',layout).group(1))
        priorities=sum(bool(item[3]&4) for item in descriptors)
        if layout.startswith('crowded'):
            assert sum(descriptors,[])==producer[sample%64], 'injected list differs from production C emitter'
            assert priorities==30
        else:
            assert priorities==32+2*(sample%3)
            expected_descriptors=[[8+(n%10)*16,24+16*(n//10),10+n%48,(n%4)|4] for n in range(priorities)]
            if 'overlap' in layout:
                for n in range(16):expected_descriptors[n][:2]=[80+(n%4)*8,96+8*(n//4)]
            variant=sample//12;frame=116+sample%12
            for q in range(9):
                expected_descriptors.append([82+2*(variant%3)+(q%3)*8,97+3*(variant//3)+(q//3)*8,actor_frames[464+(frame-116)*9+q],actor_flags[frame]])
            assert descriptors==expected_descriptors
        assert all(item[3]&4 for item in descriptors[:priorities])
        assert not any(item[3]&24 for item in descriptors), 'whole-body metadata has returned'
    matching=[]
    priorities=0
    for n in range(limit):
        x,y,index,flags=memory[symbols['sprites']+n*4:symbols['sprites']+n*4+4]
        priorities+=bool(flags&4)
        if x>=240 or y>=208: continue
        dx,dy=x&7,y&7
        bank=bonus_source if flags>>6==1 else source
        pixels=bytes(bank[index*32:(index+1)*32])
        for ty in range(2 if dy else 1):
            for tx in range(2 if dx else 1):
                pos=(y//8+ty)*30+x//8+tx
                if x//8+tx>=30 or y//8+ty>=26: continue
                if pos not in expected and len(expected)>=54: continue
                tile=memory[symbols['vram']+pos]-128
                before=expected.get(pos,bytearray(rom[tile*32:(tile+1)*32]))
                expected[pos]=reference(pixels,before,dx,dy,tx,ty,bool(flags&1),bool(flags&2))
        if expected.keys()==actual.keys() and all(list(value)==actual[pos] for pos,value in expected.items()):
            matching.append(n+1)
    if is_crowd:
        assert matching and max(matching)>=priorities,(layout,matching,priorities)
        if layout.startswith('crowded'):crowd_prefixes.append(max(matching)-priorities)
        else:late_prefixes.append(max(matching)-priorities)
        continue
    expected_count=len(expected) if layout=='pumping' else 54 if layout=='aligned50bonus' else 50
    assert count==len(expected)==expected_count,(layout,count,len(expected),expected_count,matching,limit)
    assert matching and limit in matching,(layout,matching)
    print(f'{layout}: PASS (all {count*32:,} actual emulator RAM pixel bytes match reference)')
if crowd_prefixes:print(f'Crowd variants: PASS ({len(crowd_prefixes)} production lists, exact per-source pixel prefixes, all 30 priority tiles retained; matching enemy prefix {min(crowd_prefixes)}..{max(crowd_prefixes)} tiles)')
if late_prefixes:print(f'Late inflated actors: PASS ({len(late_prefixes)} captures; {late_prefixes.count(9)} complete, {sum(0<n<9 for n in late_prefixes)} partial, {late_prefixes.count(0)} absent; all priority art retained)')
