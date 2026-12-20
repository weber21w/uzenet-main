#!/usr/bin/env python3
"""Check original live inputs through native planning and continuous mixed raster.

The host supplies only original ROM/CPU/PPU bytes and the control arguments.
Native foreground composition, row sharing, cache pointers, initial cache,
BG recomposition, interleaving, publication and raster setup run in one resident
AVR executable. This remains cold static setup; streaming fallback, incremental
game updates, source work/audio scheduling and gameplay remain unfinished.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from audit_mux_plan import package
from build_mux_native_video import build
from check_fat import write_memory
from check_sparse import palette_lut
from check_sparse_pixel_kernel import expected
from direct_frame_format import to_sparse
from generate_sparse_scanline import WIDTHS
from mainloop_oracle import WorkEmulator
from mux_native_inputs import corpus
from mux_shared_format import shared_plan
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    directory,elf,syms,deps = build(args)
    frames,bindings,rom_hash = corpus(args.reference)
    if args.match:
        frames = [r for r in frames if args.match in r['name']]
    if args.limit:
        frames = frames[:args.limit]
    assert frames
    paths = ('tools/check_mux_native_video.py','tools/build_mux_native_video.py','tools/mux_native_inputs.py',
        'tools/mux_shared_format.py','tools/mux_format.py','tools/audit_mux_plan.py',
        'tools/generate_mux_field_scanline.py','tools/generate_mux_scanline.py','tools/generate_packed_scanline.py',
        'tools/generate_repeat_scanline.py','tools/generate_sparse_scanline.py','tools/check_fat.py',
        'tools/check_sparse.py','tools/check_sparse_pixel_kernel.py','tools/direct_frame_format.py',
        'tools/sparse_format.py','tools/nes_colors.py','tools/title_assets.py','tools/mainloop_oracle.py','tools/emulator.py',
        'tools/rom.py','data/stream/nes-dac.bin','data/storage.inc','data/stream/config.inc','data/sparse/pair-encode.bin',
        'data/SpyVsSpy.dat')
    hashes = {p:h(ROOT/p) for p in paths}
    dependencies = {str(p):h(p) for p in deps}
    run = directory/'run'
    run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():
        (run/'coderom.bin').symlink_to('/dev/null')
    a = lambda n: syms[n] & 65535
    results = []
    pixels = 0
    for frame in frames:
        chosen = shared_plan(frame['field'])
        admitted = chosen['admitted']
        raw = to_sparse(frame['field'])
        result = dict(name=frame['name'],source=frame['source'],source_sha256=frame['source_sha256'],
            admitted=admitted,native_fields=0,unsupported_emphasis=bool(raw[6]&224))
        with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
            def stop(label):
                emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
                assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
            stop('mux_field_ready')
            write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
            write_memory(emu,'SPIRAM',0x10000,frame['cpu'])
            write_memory(emu,'SPIRAM',0x15000,frame['video'])
            write_memory(emu,'SPIRAM',0x18000,bytes([0x97])*23775)
            write_memory(emu,'SPIRAM',0x1dd00,bytes([0xb7])*1696)
            write_memory(emu,'SRAM',a('mux_field_kind'),b'\1')
            write_memory(emu,'SRAM',a('mux_native_control'),frame['cpu'][:2]+b'\xd7')
            write_memory(emu,'SRAM',a('mux_fg_cache'),bytes([0xf7])*1571)
            lut_seed = bytes((i*53+19)&255 for i in range(1025))
            write_memory(emu,'SRAM',a('mux_lut'),lut_seed)
            audio_seed = bytes((i*37+11)&255 for i in range(24))
            write_memory(emu,'SRAM',a('spy_packed_audio'),audio_seed)
            stop('spy_mux_native_field')
            before = emu.command('READ_REGS')
            stop('mux_field_done')
            status = emu.memory('SRAM',a('mux_native_status'),1)[0]
            assert status == (0 if admitted else 2),(frame['name'],status)
            assert emu.memory('SRAM',a('spy_packed_audio'),24) == audio_seed,'Cold OAM does not alias audio'
            assert emu.memory('SRAM',a('mux_lut'),1025) == lut_seed
            assert emu.memory('SRAM',a('mux_palette_bands'),256) == frame['cpu'][0x200:0x300]
            assert emu.memory('SRAM',syms['render_lines_count'] & 65535,1) == b'\0'
            result['native_status'] = status
            result['cold_prepare_dispatch_cycles'] = emu.command('READ_REGS')['cycle']-before['cycle']
            if not admitted:
                assert emu.memory('SPIRAM',0x18000,1) == b'\0'
                results.append(result)
                continue
            gold = bytearray(package(frame['field'],chosen))
            gold[4] = 2
            assert emu.memory('SPIRAM',0x18000,len(gold)) == gold
            plan_path = directory/'plans'/(frame['name']+'.mux')
            write_if_changed(plan_path,bytes(gold))
            result.update(plan_file=str(plan_path.relative_to(ROOT)),plan_sha256=h(plan_path),
                used_cache_bytes=chosen['distinct_foreground_bytes'],unique_rows=chosen['distinct_foreground_rows'])
            if result['unsupported_emphasis']:
                stop('mux_field_run')
                stop('mux_field_done')
                assert emu.memory('SRAM',a('mux_field_status'),1) == b'\1'
                assert emu.memory('SRAM',syms['render_lines_count'] & 65535,1) == b'\0'
                results.append(result)
                continue
            external = emu.memory('SPIRAM',0,0x20000)
            stop('mux_field_armed')
            assert emu.memory('SRAM',a('mux_fg_cache'),1571) == chosen['initial']
            lut = palette_lut(raw[16:48],raw[6])
            assert emu.memory('SRAM',a('mux_lut'),1025) == lut
            expanded_palettes = bytes((a('mux_lut')>>8)+((gold[64+band*4+i//4]>>(i%4*2))&3)
                for band in range(15) for i in range(16))
            assert emu.memory('SRAM',a('mux_palette_bands'),240) == expanded_palettes
            emu.command('VIDEO_BEAM ENABLE')
            offsets = struct.unpack_from('<241H',raw,64)
            digest = sha256()
            first_clocks = []
            for index in range(2):
                previous = None
                for y in range(240):
                    emu.command(f'RASTER_BREAK SET {y+9} 1776');emu.wait()
                    beam = emu.command('VIDEO_BEAM READ 0 1820')
                    if previous is not None:
                        assert beam['line_start_abs']-previous == 1820
                    else:
                        first_clocks.append(beam['line_start_abs'])
                    previous = beam['line_start_abs']
                    rgb = expected(raw[606+offsets[y]:606+offsets[y+1]],raw[546+y//16*4:550+y//16*4],raw[16:48],raw[6])
                    expanded = bytes(v for x,v in enumerate(rgb) for _ in range(WIDTHS[x%8]))
                    assert bytes(beam['pixels'][299:1771]) == expanded,(frame['name'],index,y,'Native-plan original pixels')
                    assert beam['pixels'][1771:1776] == [0]*5
                    pixels += 256
                    digest.update(rgb)
                emu.command('RASTER_BREAK CLEAR')
                stop('mux_field_cache_complete')
                assert emu.memory('SRAM',a('mux_fg_cache'),1571) == chosen['initial']
                assert emu.memory('IO',0x22,1)[0]&16
                stop('spy_video_mux')
                assert emu.memory('SRAM',a('mux_reset_calls'),1) == b'\1'
                assert emu.memory('SRAM',a('mux_reload_late'),1) == b'\0'
            assert first_clocks[1]-first_clocks[0] == 476840
            assert emu.memory('SRAM',a('mux_lut'),1025) == lut
            assert emu.memory('SPIRAM',0,0x20000) == external
            assert not emu.memory('IO',0x4d,1)[0]&64
            result.update(native_fields=2,rgb_sha256=digest.hexdigest(),line_clocks=1820,field_clocks=476840,
                host_row_updates=False,cache_resets_after_startup=0)
        results.append(result)
        print(f"PASS: native plan and two native fields, {frame['name']}",flush=True)
    assert hashes == {p:h(ROOT/p) for p in hashes} and all(h(p) == v for p,v in bindings.items())
    assert all(h(p) == v for p,v in dependencies.items())
    report = dict(passed=True,scope=__doc__,sources=hashes,dependencies=dependencies,
        bindings={str(p):v for p,v in bindings.items()},rom_sha256=rom_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),cases=len(results),results=results,
        native_fields=sum(r['native_fields'] for r in results),native_pixel_checks=pixels,
        capacity_rejections=sum(not r['admitted'] for r in results),emphasis_rejections=sum(r['admitted'] and r['unsupported_emphasis'] for r in results),
        source_to_plan_and_raster_same_executable=True,host_plans_supplied=False,native_dictionary_implemented=True,
        native_streaming_fallback_implemented=False,incremental_preparation_implemented=False,
        production_deadline_qualified=False,full_game_fit_qualified=False,physical_board_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit or args.match else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--reference',default=str(ROOT/'data/reference'))
    p.add_argument('--match')
    p.add_argument('--limit',type=int)
    main(p.parse_args())
