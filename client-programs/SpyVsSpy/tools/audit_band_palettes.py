#!/usr/bin/env python3
"""Count original room/HUD colors before choosing a split-palette video format.

Evaluate every active room with the original ROM in each viewport. Count source
palette colors actually used by background pixels in the approved crop, per
scanline and per 96-line room/HUD band. This is an audit of room drawing, not a
proof for all gameplay overlays, sprite states, fades or endings.
"""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import sys
from rom import ROOT, Rom, source_rom, chr_pixels, write_if_changed
from room_assets import extract_room_data
from runtime_reference import call
from title_assets import dac
from nes_colors import NES_REFERENCE_RGB
from check_sparse import scenes,reference_line
from split_palette_probe import add_records,NINE_COLOR_PLACEMENTS


def main(a):
    if a.py65_path: sys.path.insert(0,str(Path(a.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom=Rom.read(source_rom());tiles=chr_pixels(rom.chr)
    rooms=json.loads(extract_room_data(rom)[0]['rooms/metadata.json'])
    paths=('tools/audit_band_palettes.py','tools/rom.py','tools/room_assets.py',
           'tools/runtime_reference.py','tools/check_graphics.py','tools/check_ppu.py',
           'tools/title_assets.py','tools/nes_colors.py','tools/check_sparse.py',
           'tools/audit_reference.py','tools/sparse_format.py','tools/split_palette_probe.py','tools/metasprites.py')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    rows=[]
    for level in range(8):
        initial=bytearray(2048);initial[0]=0x90;initial[1]=0x1e
        initial[0x7af]=2;initial[0x7b0]=level;initial[0xe2]=1
        cpu,video,*_=call(MPU,rom,0x9a00,0x9a13,initial,bytes(2084),bytes(3))
        for room in rooms['levels'][level]['active_cells']:
            for actor in (0,32):
                state=bytearray(cpu);state[0xbb]=actor
                state[0x22+actor:0x25+actor]=bytes((room['x'],room['y'],room['floor']))
                after,view,*_=call(MPU,rom,0xca89,0x7000,state,video,bytes(3))
                base=(after[0]&1)*1024
                first=16 if actor==0 else 120;lines=[]
                for y in range(first,first+96):
                    colors=set()
                    for tx in range(2,30):
                        attr=view[base+960+(y//32)*8+tx//4]
                        pal=(attr>>((y//16%2)*4+(tx//2%2)*2))&3
                        tile=((after[0]>>4)&1)*256+view[base+y//8*32+tx]
                        for pixel in tiles[tile][(y%8)*8:(y%8+1)*8]:
                            colors.add(view[2048+(pal*4+pixel if pixel else 0)]&63)
                    lines.append(sorted(colors))
                colors=set().union(*map(set,lines))
                sprite_colors={view[2048+16+p*4+i]&63 for p in range(4) for i in (1,2,3)}
                rows.append(dict(level=level,cell=room['index'],actor=actor,
                    background_colors=sorted(colors),background_count=len(colors),
                    dac_background_count=len({dac(NES_REFERENCE_RGB[c]) for c in colors}),
                    max_scanline_dac_colors=max(len({dac(NES_REFERENCE_RGB[c]) for c in line}) for line in lines),
                    with_all_sprite_palettes=sorted(colors|sprite_colors),
                    max_scanline_colors=max(map(len,lines)),scanline_colors=lines))
        print(f'Audited original room palettes: level {level}, {len(rows)} views',flush=True)
    # A separate displayed-pixel oracle includes the actual admitted sprites.
    # The room audit's union of all four sprite palettes is conservative; it
    # does not assert that every color can occur together in legal gameplay.
    captures,bindings=scenes(rom,ROOT/'data/reference');hashes.update(bindings)
    displayed=[]
    for name,state,ppu in captures:
        if not name.startswith('captured-') or 'title' in name:continue
        for actor,(lo,hi) in enumerate(((16,112),(120,216))):
            lines=[set(reference_line(tiles,state,ppu,y)[3][16:240]) for y in range(lo,hi)]
            colors=set().union(*lines)
            displayed.append(dict(name=name,actor=actor,colors=sorted(colors),
                color_count=len(colors),max_scanline_colors=max(map(len,lines)),
                dac_color_count=len({dac(NES_REFERENCE_RGB[c]) for c in colors})))
    _,state,ppu=next(c for c in captures if c[0]=='captured-after-a')
    state=add_records(rom,state,NINE_COLOR_PLACEMENTS)
    lines=[set(reference_line(tiles,state,ppu,y)[3][16:240]) for y in range(16,112)]
    colors=set().union(*lines);regions=[];start=16;used=set()
    for y in range(16,112,8):
        block=set().union(*lines[y-16:y-8])
        assert len(block)<=8,'probe needs more than eight colors in one tile row'
        if len(used|block)>8:
            regions.append(dict(source_y=[start,y],colors=sorted(used)));start=y;used=set()
        used|=block
    regions.append(dict(source_y=[start,112],colors=sorted(used)))
    assert len(colors)==9
    write_if_changed(ROOT/'data/analysis/nine-color-probe.cpu',state)
    write_if_changed(ROOT/'data/analysis/nine-color-probe.ppu',ppu)
    probe=dict(scope='Original-asset renderer challenge; full-game reachability is not established.',
               source_capture='captured-after-a',records=[list(p) for p in NINE_COLOR_PLACEMENTS],
               colors=sorted(colors),color_count=len(colors),max_scanline_colors=max(map(len,lines)),
               eight_color_tile_aligned_regions=regions,
               cpu_sha256=sha256(state).hexdigest(),ppu_sha256=sha256(ppu).hexdigest())
    report=dict(passed=True,scope=__doc__,sources=hashes,rom_sha256=rom.digest,
                source_x=[16,240],source_y_bands=[[16,112],[120,216]],room_views=len(rows),
                band_background_counts=dict(sorted(Counter(r['background_count'] for r in rows).items())),
                max_background_colors=max(r['background_count'] for r in rows),
                max_scanline_colors=max(r['max_scanline_colors'] for r in rows),
                max_dac_background_colors=max(r['dac_background_count'] for r in rows),
                max_scanline_dac_colors=max(r['max_scanline_dac_colors'] for r in rows),
                max_colors_with_all_sprite_palettes=max(len(r['with_all_sprite_palettes']) for r in rows),
                all_background_bands_fit_four_colors=all(r['background_count']<=4 for r in rows),
                all_background_scanlines_fit_four_colors=all(r['max_scanline_colors']<=4 for r in rows),
                captured_displayed_bands=displayed,
                maximum_captured_displayed_colors=max(r['color_count'] for r in displayed),
                nine_color_probe=probe,
                eight_colors_per_band_full_game_qualified=False,
                results=rows)
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    write_if_changed(ROOT/'data/analysis/band-palettes.json',json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('results','sources','scope')},indent=2))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--py65-path');main(p.parse_args())
