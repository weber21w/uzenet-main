#!/usr/bin/env python3
"""Check autonomous mixed-field scanout/refill from host-reference MUXR plans.

The native mode fetches every row header, palette and refill without host row
updates. Planning remains a host test input; gameplay, dense-OAM admission,
native plan production and physical board geometry remain unfinished.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from build_mux_video import build
from check_fat import write_memory
from check_sparse import palette_lut
from check_sparse_pixel_kernel import expected
from direct_frame_format import to_sparse
from generate_sparse_scanline import WIDTHS
from mainloop_oracle import WorkEmulator
from mux_format import plan
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def field_input(row):
    source = ROOT/row['plan_file']
    assert h(source) == row['plan_sha256']
    value = bytearray(source.read_bytes())
    assert value[:5] == b'MUXR\1'
    value[4] = 2
    value[54] = int(row['new_foreground_bytes'] != 0)
    return bytes(value)


def main(args):
    directory,elf,syms,deps = build(args)
    a = lambda n: syms[n] & 65535
    audit_path = ROOT/'data/tests/mux-plan/report.json'
    audit_hash = h(audit_path)
    audit = json.loads(audit_path.read_text())
    assert audit['passed'] and all(h(ROOT/p) == v for p,v in audit['sources'].items())
    rows = audit['results'][:args.limit] if args.limit else audit['results']
    paths = ('tools/check_mux_field.py','tools/build_mux_video.py','tools/generate_mux_field_scanline.py',
        'tools/generate_mux_scanline.py','tools/generate_packed_scanline.py','tools/generate_repeat_scanline.py',
        'tools/generate_sparse_scanline.py','tools/check_fat.py','tools/check_sparse.py','tools/check_sparse_pixel_kernel.py',
        'tools/mainloop_oracle.py','tools/emulator.py','tools/direct_frame_format.py','tools/mux_format.py',
        'tools/sparse_format.py','tools/nes_colors.py','tools/title_assets.py','data/stream/nes-dac.bin')
    hashes = {p:h(ROOT/p) for p in paths}
    dependencies = {str(p):h(p) for p in deps}
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    results = []
    pixels = checked_caches = 0
    for row in rows:
        field = (ROOT/row['source']).read_bytes()
        assert h(ROOT/row['source']) == row['source_sha256']
        planned = plan(field,1536)
        assert planned['admitted']
        raw = to_sparse(field)
        offsets = struct.unpack_from('<241H',raw,64)
        data = field_input(row)
        input_path = directory/'inputs'/(row['name']+'.mux')
        write_if_changed(input_path,data)
        expanded_palettes = bytes((a('mux_lut') >> 8)+((data[64+band*4+i//4] >> (i % 4*2)) & 3)
            for band in range(15) for i in range(16))
        with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
            def stop(label):
                emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
                assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
            stop('mux_field_ready')
            write_memory(emu,'SPIRAM',0x18000,data)
            initial = bytes((i*37+19) & 255 for i in range(1571))
            lut_seed = bytes((i*53+7) & 255 for i in range(1025))
            write_memory(emu,'SRAM',a('mux_fg_cache'),initial)
            write_memory(emu,'SRAM',a('mux_lut'),lut_seed)
            gap_base = a('mux_fg_cache')+1571
            gap = bytes((i*29+11) & 255 for i in range(a('mux_lut')-gap_base))
            write_memory(emu,'SRAM',gap_base,gap)
            if raw[6] & 224:
                stop('mux_field_done')
                assert emu.memory('SRAM',a('mux_field_status'),1) == b'\1'
                assert emu.memory('SRAM',a('mux_fg_cache'),1571) == initial
                assert emu.memory('SRAM',a('mux_lut'),1025) == lut_seed
                results.append(dict(name=row['name'],unsupported_emphasis=True,rows=0))
                continue
            stop('mux_field_armed')
            assert emu.memory('SRAM',a('mux_fg_cache'),1571) == planned['initial']
            lut = palette_lut(raw[16:48],raw[6])
            assert emu.memory('SRAM',a('mux_lut'),1025) == lut
            assert emu.memory('SRAM',a('mux_palette_bands'),240) == expanded_palettes
            assert emu.memory('SRAM',a('mux_reset_calls'),1) == b'\1'
            assert emu.memory('SRAM',a('mux_reload_late'),1) == b'\0'
            emu.command('VIDEO_BEAM ENABLE')
            cache = bytearray(planned['initial'])
            previous = None
            image = bytearray()
            for y in range(240):
                emu.command(f'RASTER_BREAK SET {y+9} 1776');emu.wait()
                beam = emu.command('VIDEO_BEAM READ 0 1820')
                if previous is not None:
                    assert beam['line_start_abs']-previous == 1820, (row['name'],y,'Line interval')
                previous = beam['line_start_abs']
                packet = raw[606+offsets[y]:606+offsets[y+1]]
                palette = raw[546+y//16*4:550+y//16*4]
                rgb = expected(packet,palette,raw[16:48],raw[6])
                expanded = bytes(v for x,v in enumerate(rgb) for _ in range(WIDTHS[x % 8]))
                assert bytes(beam['pixels'][299:1771]) == expanded, (row['name'],y,'Autonomous mixed pixels',[(i,x,z) for i,(x,z) in enumerate(zip(beam['pixels'][299:1771],expanded)) if x != z][:12])
                assert beam['pixels'][1771:1776] == [0]*5
                record = planned['rows'][y]
                destination = record['write_offset']
                refill = record['refill']
                cache[destination:destination+len(refill)-1] = refill[:-1]
                if y % 16 in (0,15):
                    assert emu.memory('SRAM',a('mux_fg_cache'),1571) == cache, (row['name'],y,'Native pixel-time cache writes')
                    checked_caches += 1
                assert emu.memory('SRAM',a('spy_packed_palrow'),16) == expanded_palettes[y//16*16:y//16*16+16]
                cache[destination+len(refill)-1] = refill[-1]
                image += rgb
                pixels += 256
            emu.command('RASTER_BREAK CLEAR')
            stop('mux_field_cache_complete')
            assert bytes(cache) == planned['final_cache']
            assert emu.memory('SRAM',a('mux_fg_cache'),1571) == planned['final_cache']
            assert emu.memory('IO',0x22,1)[0] & 16
            stop('spy_video_mux')
            assert emu.memory('SRAM',a('mux_fg_cache'),1571) == planned['initial']
            resets = emu.memory('SRAM',a('mux_reset_calls'),1)[0]
            assert resets == 1+data[54], (row['name'],'Blanking cache reset',resets,data[54])
            assert emu.memory('SRAM',a('mux_reload_late'),1) == b'\0'
            for y in (0,15,16,239):
                emu.command(f'RASTER_BREAK SET {y+9} 1776');emu.wait()
                beam = emu.command('VIDEO_BEAM READ 0 1820')
                rgb = expected(raw[606+offsets[y]:606+offsets[y+1]],raw[546+y//16*4:550+y//16*4],raw[16:48],raw[6])
                expanded = bytes(v for x,v in enumerate(rgb) for _ in range(WIDTHS[x % 8]))
                assert bytes(beam['pixels'][299:1771]) == expanded, (row['name'],y,'Second-field reset/rewind')
                pixels += 256
            emu.command('RASTER_BREAK CLEAR')
            stop('mux_field_cache_complete')
            assert emu.memory('SRAM',a('mux_fg_cache'),1571) == planned['final_cache']
            assert emu.memory('SRAM',a('mux_lut'),1025) == lut
            assert emu.memory('SRAM',a('mux_palette_bands'),240) == expanded_palettes
            assert emu.memory('SRAM',gap_base,len(gap)) == gap
            assert emu.memory('SPIRAM',0x18000,len(data)) == data
            assert not emu.memory('IO',0x4d,1)[0] & 64
        results.append(dict(name=row['name'],unsupported_emphasis=False,source=row['source'],
            source_sha256=row['source_sha256'],input_file=str(input_path.relative_to(ROOT)),input_sha256=h(input_path),
            rows=240,rgb_sha256=sha256(image).hexdigest(),cache_resets_per_field=data[54],
            second_field_probes=[0,15,16,239],initial_cache_sha256=sha256(planned['initial']).hexdigest(),
            final_cache_sha256=sha256(planned['final_cache']).hexdigest()))
        print(f"PASS: autonomous 240-row BG/FG/refill field and rewind, {row['name']}",flush=True)
    assert hashes == {p:h(ROOT/p) for p in hashes} and h(audit_path) == audit_hash
    assert all(h(p) == v for p,v in dependencies.items())
    report = dict(passed=True,scope=__doc__,sources=hashes,dependencies=dependencies,
        host_plan_report_sha256=audit_hash,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        cases=len(results),results=results,pixel_checks=pixels,cache_checkpoints=checked_caches,
        autonomous_mixed_field_scanout_implemented=True,native_cache_refill_implemented=True,
        native_row_header_fetch_implemented=True,native_palette_band_updates_implemented=True,
        blanking_cache_reset_implemented=True,host_supplies_row_updates=False,
        native_field_planner_implemented=False,all_source_inputs_qualified=False,
        physical_board_qualified=False,source_audio_controls_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int)
    main(p.parse_args())
