#!/usr/bin/env python3
"""Check exact FG row reuse, including native scanout of the dense ROM challenge.

The new dictionary is host planning, not the native allocator. All original
identities are checked, and changed immutable plans run through the unchanged
native continuous raster. No scene/palette/tile reduction is introduced. This
corpus does not prove admission of all valid source rendering inputs.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from audit_mux_plan import package,verify
from build_mux_video import build
from check_fat import write_memory
from check_sparse import palette_lut
from check_sparse_pixel_kernel import expected
from direct_frame_format import to_sparse
from generate_sparse_scanline import WIDTHS
from mainloop_oracle import WorkEmulator
from mux_shared_format import plan,shared_plan
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    args.fixture_name = 'mux-shared'
    directory,elf,syms,deps = build(args)
    a = lambda n: syms[n] & 65535
    parent_path = ROOT/'data/tests/mux-plan/report.json'
    parent_hash = h(parent_path)
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and all(h(ROOT/p) == v for p,v in parent['sources'].items())
    previous_path = ROOT/'data/tests/mux-field/report.json'
    previous_hash = h(previous_path)
    previous = json.loads(previous_path.read_text())
    assert previous['passed'] and all(h(ROOT/p) == v for p,v in previous['sources'].items())
    assert h(elf.with_suffix('.uze')) == previous['fixture_uze_sha256'], 'Unchanged native raster program/package'
    paths = ('tools/check_mux_shared.py','tools/mux_shared_format.py','tools/audit_mux_plan.py',
        'tools/mux_format.py','tools/build_mux_video.py','tools/generate_mux_field_scanline.py',
        'tools/generate_mux_scanline.py','tools/generate_packed_scanline.py','tools/generate_repeat_scanline.py',
        'tools/generate_sparse_scanline.py','tools/check_fat.py','tools/check_sparse.py','tools/check_sparse_pixel_kernel.py',
        'tools/mainloop_oracle.py','tools/emulator.py','tools/direct_frame_format.py','tools/sparse_format.py',
        'tools/nes_colors.py','tools/title_assets.py','data/stream/nes-dac.bin')
    hashes = {p:h(ROOT/p) for p in paths}
    dependencies = {str(p):h(p) for p in deps}
    frames = [dict(name=r['name'],source=r['source'],source_sha256=r['source_sha256']) for r in parent['results']]
    challenge = parent['original_chr_challenge']
    frames.append(dict(name='original-chr-oam-challenge',source=challenge['source'],source_sha256=challenge['sha256']))
    # A quick run selects the new challenge, whose previous streaming plan
    # rejected at row41. The full run also checks all changed corpus plans.
    if args.challenge_only:
        frames = frames[-1:]
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    results = []
    identities = native_pixels = native_fields = 0
    for frame in frames:
        field = (ROOT/frame['source']).read_bytes()
        assert h(ROOT/frame['source']) == frame['source_sha256']
        planned = plan(field)
        assert planned['admitted']
        proof = verify(field,planned)
        identities += proof['identities']
        immutable = planned['immutable_foreground_cache']
        changed = immutable and planned['shared_foreground_bytes'] > 0
        raw = to_sparse(field)
        data = bytearray(package(field,planned))
        data[4] = 2
        data[54] = int(planned['refill_bytes'] != 0)
        output = directory/'inputs'/(frame['name']+'.mux')
        write_if_changed(output,bytes(data))
        result = dict(**frame,plan_file=str(output.relative_to(ROOT)),plan_sha256=h(output),
            immutable_foreground_cache=immutable,foreground_bytes=planned['foreground_bytes'],
            initial_foreground_bytes=planned['initial_foreground_bytes'],
            new_foreground_bytes=planned['refill_bytes'],native_fields=0,**proof)
        if immutable:
            result.update(distinct_foreground_rows=planned['distinct_foreground_rows'],
                distinct_foreground_bytes=planned['distinct_foreground_bytes'],
                shared_foreground_bytes=planned['shared_foreground_bytes'])
        if not changed:
            results.append(result)
            continue
        assert not raw[6] & 224 and data[54] == 0
        offsets = struct.unpack_from('<241H',raw,64)
        with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
            def stop(label):
                emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
                assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
            stop('mux_field_ready')
            write_memory(emu,'SPIRAM',0x18000,data)
            write_memory(emu,'SRAM',a('mux_fg_cache'),bytes([0xd7])*1571)
            write_memory(emu,'SRAM',a('mux_lut'),bytes([0x97])*1025)
            stop('mux_field_armed')
            assert emu.memory('SRAM',a('mux_fg_cache'),1571) == planned['initial']
            lut = palette_lut(raw[16:48],raw[6])
            assert emu.memory('SRAM',a('mux_lut'),1025) == lut
            assert emu.memory('SRAM',a('mux_reset_calls'),1) == b'\1'
            assert emu.memory('SRAM',a('mux_reload_required'),1) == b'\0'
            emu.command('VIDEO_BEAM ENABLE')
            rgb_digest = sha256()
            previous = None
            for index in range(2):
                for y in range(240):
                    emu.command(f'RASTER_BREAK SET {y+9} 1776');emu.wait()
                    beam = emu.command('VIDEO_BEAM READ 0 1820')
                    if previous is not None and y:
                        assert beam['line_start_abs']-previous == 1820
                    previous = beam['line_start_abs']
                    packet = raw[606+offsets[y]:606+offsets[y+1]]
                    rgb = expected(packet,raw[546+y//16*4:550+y//16*4],raw[16:48],raw[6])
                    expanded = bytes(v for x,v in enumerate(rgb) for _ in range(WIDTHS[x%8]))
                    assert bytes(beam['pixels'][299:1771]) == expanded,(frame['name'],index,y,'Shared original pixels')
                    assert beam['pixels'][1771:1776] == [0]*5
                    native_pixels += 256
                    rgb_digest.update(rgb)
                emu.command('RASTER_BREAK CLEAR')
                stop('mux_field_cache_complete')
                assert emu.memory('SRAM',a('mux_fg_cache'),1571) == planned['initial']
                assert emu.memory('IO',0x22,1)[0] & 16
                stop('spy_video_mux')
                assert emu.memory('SRAM',a('mux_reset_calls'),1) == b'\1', 'No blanking cache reset needed'
                assert emu.memory('SRAM',a('mux_reload_late'),1) == b'\0'
                assert emu.memory('SRAM',a('mux_fg_cache'),1571) == planned['initial']
            assert emu.memory('SRAM',a('mux_lut'),1025) == lut
            assert emu.memory('SPIRAM',0x18000,len(data)) == data
            assert not emu.memory('IO',0x4d,1)[0] & 64
        result.update(native_fields=2,native_rgb_sha256=rgb_digest.hexdigest(),cache_resets_after_startup=0)
        native_fields += 2
        results.append(result)
        print(f"PASS: two continuous exact shared-FG fields, {frame['name']}, {planned['distinct_foreground_bytes']} cache bytes",flush=True)
    assert hashes == {p:h(ROOT/p) for p in hashes} and h(parent_path) == parent_hash and h(previous_path) == previous_hash
    assert all(h(p) == v for p,v in dependencies.items())
    report = dict(passed=True,scope=__doc__,sources=hashes,dependencies=dependencies,
        host_plan_report_sha256=parent_hash,previous_native_field_report_sha256=previous_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),rom_sha256=parent['rom_sha256'],
        cases=len(results),results=results,host_identity_checks=identities,native_fields=native_fields,
        native_pixel_checks=native_pixels,selected_cache_bytes=1536,
        exact_row_reuse_host_implemented=True,exact_row_reuse_native_scanout_qualified=True,
        native_cache_planner_implemented=False,all_source_rendering_inputs_qualified=False,
        production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('challenge-report.json' if args.challenge_only else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--challenge-only',action='store_true')
    main(p.parse_args())
