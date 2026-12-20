#!/usr/bin/env python3
"""Verify native live-input BG preparation feeding complete direct raster fields.

Only original BG-only fields are eligible. Foreground caching, continuous
production, source-work/audio control timing and hardware geometry remain open.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from build_direct_live_video import build
from check_fat import write_memory
from check_sparse import scenes,palette_lut
from check_sparse_pixel_kernel import expected
from direct_frame_format import BASE,HEADER,from_sparse
from generate_sparse_scanline import WIDTHS
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    parent_path = ROOT/'data/tests/direct-frame/report.json'
    parent_hash = h(parent_path)
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and all(h(ROOT/p) == v for p,v in parent['sources'].items())
    rom = Rom.read(source_rom())
    assert rom.digest == parent['rom_sha256']
    inputs,captures = scenes(rom,args.reference)
    inputs = {name:(cpu,ppu) for name,cpu,ppu in inputs}
    rows = []
    for row in parent['results']:
        raw = (ROOT/row['source']).read_bytes()
        assert h(ROOT/row['source']) == row['source_sha256']
        offsets = struct.unpack_from('<241H',raw,64)
        if not raw[6] & 224 and all(raw[606+offsets[y]:610+offsets[y]] == bytes(4) for y in range(240)):
            rows.append((row,raw,offsets))
    assert len(rows) == 5
    if args.limit:
        rows = rows[:args.limit]
    directory,elf,symbols,deps = build(args)
    paths = ('tools/check_direct_live_video.py','tools/build_direct_live_video.py','tools/direct_frame_format.py',
        'tools/check_sparse.py','tools/check_fat.py','tools/check_sparse_pixel_kernel.py','tools/mainloop_oracle.py',
        'tools/emulator.py','tools/nes_colors.py','tools/title_assets.py','tools/sparse_format.py',
        'data/SpyVsSpy.dat','data/stream/nes-dac.bin',*captures)
    hashes = {p:h(ROOT/p) for p in paths}
    dependencies = {str(p):h(p) for p in deps}
    a = lambda name: symbols[name] & 65535
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    results = []
    pixels = 0
    for row,raw,offsets in rows:
        cpu,ppu = inputs[row['name']]
        gold = from_sparse(raw)
        with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
            def stop(label):
                emu.command(f'RUN_TO {symbols[label]//2}');emu.wait()
                assert emu.command('READ_REGS')['pc'] & 0x7fff == symbols[label]//2
            stop('direct_field_ready')
            write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
            write_memory(emu,'SRAM',0x100,cpu)
            write_memory(emu,'SPIRAM',0x15000,ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes([cpu[1],0,0,0]))
            # Poison all old host-row/map locations. The adapter reads native
            # output instead; neither a generated plane nor raw row is supplied.
            write_memory(emu,'SPIRAM',0x1d000,bytes([0xd7])*0x140)
            write_memory(emu,'SPIRAM',BASE,bytes([0xa5])*len(gold))
            write_memory(emu,'SRAM',a('direct_field_length'),bytes([68,cpu[1],0,0]))
            stop('spy_direct_frame')
            before = emu.command('READ_REGS')
            stop('direct_live_generated')
            after = emu.command('READ_REGS')
            assert after['regs'][24] == 0 and after['regs'][22] | after['regs'][23] << 8 == len(gold)
            assert emu.memory('SPIRAM',BASE,len(gold)) == gold
            stop('direct_field_armed')
            assert emu.memory('SPIRAM',BASE,len(gold)) == gold
            assert emu.memory('SRAM',a('direct_workspace')+128,4) == bytes(4)
            lut = palette_lut(raw[16:48],raw[6])
            assert emu.memory('SRAM',a('direct_lut'),1025) == lut
            emu.command('VIDEO_BEAM ENABLE')
            image = bytearray()
            previous = None
            for y in range(240):
                emu.command(f'RASTER_BREAK SET {y+9} 1776');emu.wait()
                beam = emu.command('VIDEO_BEAM READ 0 1820')
                if previous is not None:
                    assert beam['line_start_abs']-previous == 1820
                previous = beam['line_start_abs']
                packet = raw[606+offsets[y]:606+offsets[y+1]]
                rgb = expected(packet,raw[546+y//16*4:550+y//16*4],raw[16:48],raw[6])
                expanded = bytes(v for x,v in enumerate(rgb) for _ in range(WIDTHS[x % 8]))
                assert bytes(beam['pixels'][299:1771]) == expanded, (row['name'],y,'Live-native field pixels')
                assert beam['pixels'][1771:1776] == [0]*5
                image += rgb
                pixels += 256
            emu.command('RASTER_BREAK CLEAR')
            stop('spy_video_direct')
            for y in (0,15,16,239):
                emu.command(f'RASTER_BREAK SET {y+9} 1776');emu.wait()
                beam = emu.command('VIDEO_BEAM READ 0 1820')
                rgb = expected(raw[606+offsets[y]:606+offsets[y+1]],raw[546+y//16*4:550+y//16*4],raw[16:48],raw[6])
                expanded = bytes(v for x,v in enumerate(rgb) for _ in range(WIDTHS[x % 8]))
                assert bytes(beam['pixels'][299:1771]) == expanded
                pixels += 256
            emu.command('RASTER_BREAK CLEAR')
            stop('spy_video_direct')
            assert emu.memory('SPIRAM',BASE,len(gold)) == gold
            assert emu.memory('SRAM',0x100,2048) == cpu
            assert emu.memory('SRAM',a('direct_lut'),1025) == lut
            assert emu.memory('IO',0x22,1)[0] & 16
        results.append(dict(name=row['name'],source=row['source'],source_sha256=row['source_sha256'],
            native_function_cycles=after['cycle']-before['cycle'],native_field_sha256=sha256(gold).hexdigest(),
            image_sha256=sha256(image).hexdigest(),rows_checked=240,second_field_probes=[0,15,16,239]))
        print(f"PASS: live native preparation -> all original BG pixels, {row['name']}",flush=True)
    assert h(parent_path) == parent_hash
    assert hashes == {p:h(ROOT/p) for p in hashes} and all(h(p) == v for p,v in dependencies.items())
    report = dict(passed=True,scope=__doc__,sources=hashes,dependencies=dependencies,
        native_frame_report_sha256=parent_hash,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        full_original_background_images=len(results),pixel_checks=pixels,results=results,
        host_supplies_generated_planes=False,native_background_preparation_feeds_scanout=True,
        original_source_ram_preserved=True,field_output_preserved=True,full_field_foreground_cache_implemented=False,
        continuous_production_implemented=False,production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--reference',default=str(ROOT/'data/reference'))
    p.add_argument('--limit',type=int)
    main(p.parse_args())
