#!/usr/bin/env python3
"""Save a full logical native DAC room image from the continuous test renderer.

This is an emulator capture from a static host-reference plan, not gameplay or
a hardware color/geometry qualification. No source art is redrawn or scaled.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from PIL import Image
from build_mux_video import build
from check_fat import write_memory
from check_mux_field import field_input
from check_sparse_pixel_kernel import expected
from direct_frame_format import to_sparse
from generate_sparse_scanline import WIDTHS
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    args.fixture_name = 'mux-room-preview'
    directory,elf,syms,deps = build(args)
    audit_path = ROOT/'data/tests/mux-plan/report.json'
    audit = json.loads(audit_path.read_text());assert audit['passed']
    row, = [r for r in audit['results'] if r['name'] == 'captured-after-a']
    data = field_input(row)
    field = (ROOT/row['source']).read_bytes()
    assert h(ROOT/row['source']) == row['source_sha256']
    raw = to_sparse(field)
    offsets = struct.unpack_from('<241H',raw,64)
    run = directory/'run';run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():dump.symlink_to('/dev/null')
    positions = []
    at = 299
    for x in range(256):positions.append(at);at += WIDTHS[x % 8]
    pixels = bytearray()
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        stop('mux_field_ready')
        write_memory(emu,'SPIRAM',0x18000,data)
        stop('mux_field_armed')
        emu.command('VIDEO_BEAM ENABLE')
        for y in range(240):
            emu.command(f'RASTER_BREAK SET {y+9} 1776');emu.wait()
            beam = emu.command('VIDEO_BEAM READ 0 1820')
            actual = bytes(beam['pixels'][p] for p in positions)
            gold = expected(raw[606+offsets[y]:606+offsets[y+1]],raw[546+y//16*4:550+y//16*4],raw[16:48],raw[6])
            assert actual == gold
            assert bytes(beam['pixels'][299:1771]) == bytes(v for x,v in enumerate(gold) for _ in range(WIDTHS[x % 8]))
            pixels += actual
        emu.command('RASTER_BREAK CLEAR')
        stop('mux_field_cache_complete')
    output = directory/'captured-after-a.png'
    # Uzebox's DAC is 3 red, 3 green, 2 blue bits; retain logical pixel size.
    rgb = bytes(v for code in pixels for v in ((code & 7)*255//7,((code >> 3) & 7)*255//7,(code >> 6)*255//3))
    Image.frombytes('RGB',(256,240),rgb).save(output)
    paths = ('tools/capture_mux_room.py','tools/check_mux_field.py','tools/build_mux_video.py',
        'tools/check_sparse_pixel_kernel.py','tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py',
        'tools/direct_frame_format.py','tools/generate_sparse_scanline.py')
    report = dict(passed=True,scope=__doc__,sources={p:h(ROOT/p) for p in paths},
        dependencies={str(p):h(p) for p in deps},host_plan_report_sha256=h(audit_path),
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        pixels=61440,native_dac_sha256=sha256(pixels).hexdigest(),width=256,height=240,
        image=str(output.relative_to(ROOT)),image_sha256=h(output),source=row['source'],source_sha256=row['source_sha256'],
        host_supplies_row_updates=False,gameplay_integrated=False,physical_board_qualified=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print('PASS: captured all 61440 native room DAC pixels, without cropping or scaling')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
