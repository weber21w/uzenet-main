"""Independent pixel oracle and measured AVR timing report for hybrid.c."""
import json
import struct
from PIL import Image


def check_hybrid(api,out):
    symbols = {v[2]:int(v[0],16)&4095 for line in (out/'hybrid.sym').read_text().splitlines()
               if len(v:=line.split())==3 and v[0].startswith('0080')}
    def read(name,size=1):
        return api.memory('SRAM',symbols[name],size)
    for _ in range(60):
        if read('hybrid_ready')==b'\x01': break
        api.frames(10)
    assert read('hybrid_ready')==b'\x01', 'Benchmark did not complete'
    assert read('hybrid_error')==b'\x00', f'Firmware error {read("hybrid_error")!r}'
    assert read('ladx_storage_status')==b'\x01'
    fixture=json.loads((out/'fixture.json').read_text())
    pack=(out/'LADXBG.DAT').read_bytes()
    _,_,rooms,_,tile_size,map_size,attr_size,_=struct.unpack_from('<4sBBHHHHH',pack)
    tiles=pack[16:16+tile_size]
    refs=struct.unpack_from('<360H',pack,16+tile_size)
    attrs=bytearray(pack[16+tile_size+map_size:16+tile_size+map_size+360])
    for row in (11,12): attrs[row*20+10]|=0x80
    palette=pack[16+tile_size+map_size+attr_size:]
    sprite_data=fixture['sprite_pixels']
    sprite_palette=fixture['palettes']
    pictures=[]
    expected_frames=[]
    for frame in range(2):
        expected=bytearray(23040)
        priority=bytearray(23040)
        for y in range(144):
            for x in range(160):
                cell=y//8*20+x//8
                ref=refs[cell]
                packed=tiles[ref+(y%8)*2+(x%8)//4]
                color=(packed>>(6-2*(x%4)))&3
                if frame and 1<=ref//64<=4: color=(color+1)%4
                expected[y*160+x]=palette[(attrs[cell]&7)*4+color]
                priority[y*160+x]=bool(attrs[cell]&0x80 and color)
        for sx,sy,graphic,pal,flip in reversed(fixture['sprites']):
            sx+=frame
            for py in range(16):
                for px in range(16):
                    x,y=sx+px,sy+py
                    if not (0<=x<160 and 0<=y<144): continue
                    u=15-px if flip&1 else px
                    v=15-py if flip&2 else py
                    byte=sprite_data[graphic*128+v*8+u//2]
                    color=(byte>>(0 if u%2 else 4))&15
                    if color and not priority[y*160+x]:
                        expected[y*160+x]=sprite_palette[pal*16+color]
        actual=api.memory('SPIRAM',65536+frame*23040,23040)
        mismatches=sum(a!=b for a,b in zip(actual,expected))
        assert not mismatches, f'Frame {frame}: {mismatches} differing pixels'
        image=Image.new('RGB',(160,144))
        image.putdata([((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85) for c in actual])
        path=out/f'hybrid_frame_{frame}.png'
        image.resize((640,576),Image.Resampling.NEAREST).save(path)
        pictures.append(str(path))
        expected_frames.append(expected)
    # Verify that animation updated all four orientations in SPI, not just the
    # pixels of one cached row. Per two-bit lane, +1 modulo four.
    animated=api.memory('SPIRAM',16384+16+64,256)
    oracle=bytes(sum(((((b>>shift)&3)+1)&3)<<shift for shift in (0,2,4,6))
                 for b in tiles[64:320])
    assert animated==oracle, 'Four-orientation animation update differs'
    lines=int.from_bytes(read('hybrid_lines',2),'little')
    assert lines==288
    totals=struct.unpack('<3I',read('hybrid_total_ticks',12))
    maxima=struct.unpack('<3H',read('hybrid_max_ticks',6))
    elapsed=sum(totals)/lines
    # A serial DAC-buffer scanout needs at least LD (2) + OUT (1) per pixel.
    # This excludes sync, loop/setup work, animation and sprite-cache updates.
    lower_bound=elapsed+160*3
    result=dict(pixels_verified=46080,sprites=len(fixture['sprites']),
                peak_sprites_on_line=read('hybrid_peak_sprites')[0],
                changed_pixels=sum(a!=b for a,b in zip(*expected_frames)),
                total_cpu_cycles=dict(zip(('background_fetch','background_decode','sprite_blit'),totals)),
                maximum_call_cycles=dict(zip(('background_fetch','background_decode','sprite_blit'),maxima)),
                average_preparation_cycles_per_line=elapsed,
                preparation_plus_minimum_output_cycles=lower_bound,
                line_budget_cycles=1820,
                fits_serial_line_budget=lower_bound<=1820,
                animation_update_cycles=int.from_bytes(read('hybrid_animation_ticks',2),'little'),
                pictures=pictures,
                limitation='Serial SPI reads, fixed-palette AVR background decoder, C sprite blitter. Video suspended during benchmark; captures are not live scanout. Excludes capture writes and sprite cache loading from timing.')
    (out/'hybrid-results.json').write_text(json.dumps(result,indent=2)+'\n')
    return result
