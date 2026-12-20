#!/usr/bin/env python3
"""Check direct BG field pixels, native preparation and palette-band handoff.

Background-only fields use every original row and palette map. Mixed cases
repeat one prepared row; they do not implement a full-field foreground cache.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from build_direct_video import build
from check_direct_line import split
from check_fat import write_memory
from check_sparse import palette_lut
from check_sparse_pixel_kernel import expected
from emulator import Emulator
from generate_sparse_scanline import WIDTHS
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    args.fixture_name = 'direct-field'
    directory,elf,symbols,dependencies = build(args)
    a = lambda n: symbols[n] & 65535
    archives = sorted((ROOT/'data/tests/sparse-frame/fields').glob('*.bin'))
    cases = []
    for path in archives:
        raw = path.read_bytes()
        offsets = struct.unpack_from('<241H',raw,64)
        packets = [raw[606+offsets[y]:606+offsets[y+1]] for y in range(240)]
        if all(p[:4] == bytes(4) for p in packets) and not raw[6] & 224:
            cases.append((path,0,True))
        for y in {min(range(240),key=lambda y:int.from_bytes(packets[y][:4],'little').bit_count()),
                  max(range(240),key=lambda y:int.from_bytes(packets[y][:4],'little').bit_count())}:
            cases.append((path,y,False))
    if args.limit:
        cases = cases[:args.limit]
    paths = ('tools/check_direct_field.py','tools/check_direct_line.py','tools/build_direct_video.py',
        'tools/generate_direct_field_scanline.py','tools/generate_direct_scanline.py',
        'tools/generate_repeat_scanline.py','tools/generate_packed_scanline.py','tools/generate_sparse_scanline.py',
        'tools/check_sparse.py','tools/check_sparse_pixel_kernel.py','tools/check_fat.py','tools/emulator.py',
        'tools/sparse_format.py','tools/nes_colors.py','tools/title_assets.py',*(str(p.relative_to(ROOT)) for p in archives))
    hashes = {p:h(ROOT/p) for p in paths}
    deps = {str(p):h(p) for p in dependencies}
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    results = []
    pixels = 0
    source = bytes((i*73+19) & 255 for i in range(2048))
    initial = bytes((i*53+19) & 255 for i in range(278))
    lut_seed = bytes((i*53+7) & 255 for i in range(1025))
    for path,y,whole_bg in cases:
        raw = path.read_bytes()
        offsets = struct.unpack_from('<241H',raw,64)
        packets = [raw[606+offsets[row]:606+offsets[row+1]] for row in range(240)]
        packet = packets[y]
        pal = raw[546+y//16*4:550+y//16*4]
        maps = raw[546:606] if whole_bg else pal*15
        with Emulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
            def stop(label):
                emu.command(f'RUN_TO {symbols[label]//2}');emu.wait()
                assert emu.command('READ_REGS')['pc'] & 0x7fff == symbols[label]//2
            stop('direct_field_ready')
            write_memory(emu,'SRAM',0x100,source)
            write_memory(emu,'SRAM',a('direct_workspace'),initial)
            write_memory(emu,'SRAM',a('direct_lut'),lut_seed)
            write_memory(emu,'SRAM',a('direct_field_length'),bytes([len(packet),raw[6]]))
            write_memory(emu,'SPIRAM',0x1d000,packet)
            write_memory(emu,'SPIRAM',0x1d100,maps)
            write_memory(emu,'SPIRAM',0x15800,raw[16:48])
            if raw[6] & 224:
                stop('direct_field_done')
                assert emu.memory('SRAM',a('direct_field_status'),1) == b'\1'
                assert emu.memory('SRAM',a('direct_lut'),1025) == lut_seed
                results.append(dict(source=str(path.relative_to(ROOT)),y=y,unsupported_emphasis=True,whole_original_bg=False))
                continue
            stop('direct_field_armed')
            workspace = bytearray(split(packet,initial))
            last = maps[-4:]
            workspace[256:272] = bytes((last[i//4] >> (i % 4*2)) & 3 for i in range(16))
            assert emu.memory('SRAM',a('direct_workspace'),278) == workspace
            expanded_maps = bytes(9+((maps[band*4+i//4] >> (i % 4*2)) & 3) for band in range(15) for i in range(16))
            expanded_maps += expanded_maps[:16]
            assert emu.memory('SRAM',a('spy_packed_palrow'),256) == expanded_maps
            bg = b''.join(p[4:] for p in packets) if whole_bg else bytes(workspace[192:256])*240
            assert len(bg) == 15360
            if whole_bg:
                write_memory(emu,'SPIRAM',0x18000,bg)
            else:
                assert emu.memory('SPIRAM',0x18000,15360) == bg
            # Poison the preparation copy: visible BG must come from SPI.
            workspace[192:256] = bytes((i*37+0xa5) & 255 for i in range(64))
            write_memory(emu,'SRAM',a('direct_workspace')+192,workspace[192:256])
            emu.command('VIDEO_BEAM ENABLE')
            previous = None
            image = bytearray()
            checked = 0
            for row in (range(240) if whole_bg else (0,1,14,15,16,17,30,31,32,223,224,238,239)):
                emu.command(f'RASTER_BREAK SET {row+9} 1776');emu.wait()
                beam = emu.command('VIDEO_BEAM READ 0 1820')
                if previous:
                    assert beam['line_start_abs']-previous[1] == (row-previous[0])*1820
                previous = row,beam['line_start_abs']
                page = maps[row//16*4:row//16*4+4]
                rgb = expected(packets[row] if whole_bg else packet,page,raw[16:48],raw[6])
                expanded = bytes(v for x,v in enumerate(rgb) for _ in range(WIDTHS[x % 8]))
                assert bytes(beam['pixels'][299:1771]) == expanded, (path.name,y,row,'Direct field pixels',[(i,x,z) for i,(x,z) in enumerate(zip(beam['pixels'][299:1771],expanded)) if x != z][:8])
                assert beam['pixels'][1771:1776] == [0]*5
                band = row//16
                current = bytearray(expanded_maps[band*16:band*16+16])
                if row % 16 == 15:
                    current[:8] = expanded_maps[(band+1)*16:(band+1)*16+8]
                assert emu.memory('SRAM',a('spy_packed_palrow'),16) == current, (row,'Live palette band')
                assert emu.memory('SRAM',a('spy_packed_palrow')+16,240) == expanded_maps[16:]
                if whole_bg:
                    image += rgb
                checked += 1;pixels += 256
            emu.command('RASTER_BREAK CLEAR')
            stop('spy_video_direct')
            assert emu.memory('SRAM',0x100,2048) == source
            assert emu.memory('SRAM',a('direct_lut'),1025) == palette_lut(raw[16:48],raw[6])
            assert emu.memory('SRAM',a('direct_workspace'),278) == workspace
            assert emu.memory('SPIRAM',0x18000,len(bg)) == bg
            assert emu.memory('IO',0x22,1)[0] & 16, 'SPI must be released at field exit'
            if whole_bg:
                for again in (0,15,16,239):
                    emu.command(f'RASTER_BREAK SET {again+9} 1776');emu.wait()
                    beam = emu.command('VIDEO_BEAM READ 0 1820')
                    original = expected(packets[again],maps[again//16*4:again//16*4+4],raw[16:48],raw[6])
                    expanded = bytes(v for x,v in enumerate(original) for _ in range(WIDTHS[x % 8]))
                    assert bytes(beam['pixels'][299:1771]) == expanded, (path.name,again,'Second-field palette/stream reset')
                    pixels += 256
                emu.command('RASTER_BREAK CLEAR')
                stop('spy_video_direct')
            results.append(dict(source=str(path.relative_to(ROOT)),y=y,unsupported_emphasis=False,
                whole_original_bg=whole_bg,rows_checked=checked,pixel_sha256=sha256(image).hexdigest() if image else None,
                background_payload_bytes=15360))
        print(f'PASS: direct field {path.stem} '+('all original BG rows' if whole_bg else f'prepared row{y}'),flush=True)
    assert hashes == {p:h(ROOT/p) for p in paths} and deps == {p:h(p) for p in deps}
    report = dict(passed=True,scope=__doc__,sources=hashes,dependencies=deps,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        cases=len(results),pixel_checks=pixels,results=results,direct_background_field_streaming_implemented=True,
        palette_band_updates_implemented=True,foreground_cache_rows=1,all_scene_streaming_qualified=False,
        production_deadline_qualified=False,physical_board_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int)
    main(p.parse_args())
