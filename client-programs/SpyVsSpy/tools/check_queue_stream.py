#!/usr/bin/env python3
"""Check autonomous bounded prefix/body/publication flow over original fields.

One captured scene is checked at all240 rows against original-field pixels.
Other scenes are byte/ownership/service probes: missing receive capacity and
palette-band updates remain explicit limitations, not accepted fidelity changes.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from build_queue_video import build
from check_fat import write_memory
from check_sparse import palette_lut
from check_sparse_pixel_kernel import expected
from emulator import Emulator
from generate_sparse_scanline import WIDTHS
from repeat_frame_format import BASE,STRIDE,rows
from repeat_format import expand
from rom import ROOT,write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def model(raw,rotation,base,initial):
    packets = [p for p,pal in rows(raw,2)]
    tags = { (rotation+i) % 3:i for i in range(3) }
    lengths = [len(packets[tags[i]]) for i in range(3)]
    writer = (rotation+2) % 3
    ready = [(rotation+1) % 3]
    displayed = rotation
    next_slot = None
    active = 2
    remaining = len(packets[2])
    offset = 0
    left = 237
    pointer = base+writer*128
    q = bytearray(struct.pack('<H',base)+bytes(lengths)+bytes([(rotation+1) % 3,writer,1,rotation,1])+
                  struct.pack('<H',pointer)+bytes([remaining]))
    working = bytearray(initial)
    for i in range(2):
        physical = (rotation+i) % 3
        working[physical*128:physical*128+len(packets[i])] = packets[i]
    pal = raw[546:550]
    working[384:400] = bytes(9+((pal[i//4] >> (i % 4*2)) & 3) for i in range(16))
    working[400:404] = pal
    start = bytes(q),bytes(working),left
    output = []
    received = prefixes = porch_received = 0
    for y in range(240):
        if next_slot is not None:
            assert ready.pop(0) == next_slot
            displayed = next_slot
            q[5] = (displayed+1) % 3
        porch = min(3,remaining) if active is not None else 0
        if active is None and left and len(ready) < 2:
            index = 240-left
            assert index < 240
            writer = q[6]
            assert writer != displayed and writer not in ready
            tags[writer] = index
            active = index
            remaining = len(packets[index])
            offset = 0
            pointer = base+128*writer
            q[2+writer] = remaining
            q[9] = 1
            left -= 1
            prefixes += 1
        source_y = tags[displayed]
        p = packets[source_y]
        capacity = 2*int.from_bytes(p[8:12],'little').bit_count() if p[:4] == b'\xff'*4 else 0
        count = min(remaining,capacity+porch)
        porch_received += porch
        if active is not None:
            working[128*writer+offset:128*writer+offset+count] = packets[active][offset:offset+count]
            offset += count
            remaining -= count
            received += count
            pointer += count
            if not remaining:
                ready.append(writer)
                q[6] = (writer+1) % 3
                q[9] = 0
                active = None
        q[7],q[8] = len(ready),displayed
        next_slot = ready[0] if ready else None
        output.append(dict(source_y=source_y,state=bytes(q),buffer=bytes(working),left=left,
                           pointer=pointer,remaining=remaining,prefixes=prefixes,received=received,porch_received=porch_received))
    final = bytearray(q)
    final[10:12] = struct.pack('<H',pointer)
    final[12] = remaining
    return packets,start,output,bytes(final)


def main(args):
    args.fixture_name = 'queue-stream'
    directory,elf,symbols,dependencies = build(args)
    a = lambda n: symbols[n] & 65535
    archives = sorted((ROOT/'data/tests/sparse-repeat-frame/fields').glob('*.bin'))
    target = next(p for p in archives if p.stem == 'captured-after-second-start')
    cases = {(p,i % 2,i % 3) for i,p in enumerate(archives)}
    cases.update((target,b,r) for b in range(2) for r in range(3))
    cases = sorted(cases,key=lambda c:(c[0].name,c[1],c[2]))
    if args.quick:
        cases = [(target,0,0)]
    paths = ('tools/check_queue_stream.py','tools/build_queue_video.py','tools/generate_queue_scanline.py',
        'tools/generate_repeat_rx_scanline.py','tools/generate_repeat_scanline.py','tools/generate_packed_scanline.py',
        'tools/generate_sparse_scanline.py','tools/check_sparse.py','tools/check_sparse_pixel_kernel.py','tools/check_fat.py',
        'tools/emulator.py','tools/repeat_frame_format.py','tools/repeat_format.py','tools/sparse_format.py',
        'tools/nes_colors.py','tools/title_assets.py','data/sparse/pair-vertices.bin','data/sparse/palette-indices.bin',
        'data/stream/nes-dac.bin',*(str(p.relative_to(ROOT)) for p in archives))
    hashes = {p:h(ROOT/p) for p in paths}
    deps = {str(p):h(p) for p in dependencies}
    initial = bytes((i*53+19) & 255 for i in range(406))
    source = bytes((i*73+19) & 255 for i in range(2048))
    lut_seed = bytes((i*53+7) & 255 for i in range(1025))
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    results = []
    pixels = 0
    for path,bank,rotation in cases:
        raw = path.read_bytes()
        check_pixels = path == target
        packets,start,models,final = model(raw,rotation,a('spy_packed_rows'),initial)
        with Emulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
            def stop(label):
                emu.command(f'RUN_TO {symbols[label]//2}')
                emu.wait()
                assert emu.command('READ_REGS')['pc'] & 0x7fff == symbols[label]//2

            stop('field_video_ready')
            write_memory(emu,'SRAM',0x100,source)
            write_memory(emu,'SRAM',0x900,lut_seed)
            write_memory(emu,'SRAM',a('spy_packed_rows'),initial)
            write_memory(emu,'SRAM',a('field_video_frame'),bytes([bank,0]))
            write_memory(emu,'SRAM',a('field_video_receive'),bytes([2,0,rotation]))
            base = BASE+STRIDE*bank
            write_memory(emu,'SPIRAM',base,raw)
            if raw[6] & 224:
                stop('field_video_done')
                assert emu.memory('SRAM',a('field_video_status'),1) == b'\1'
                assert emu.memory('SRAM',a('spy_packed_rows'),406) == initial
                assert emu.memory('SRAM',0x900,1025) == lut_seed
                results.append(dict(source=str(path.relative_to(ROOT)),bank=bank,rotation=rotation,unsupported_emphasis=True))
                continue
            stop('field_video_armed')
            assert emu.memory('SRAM',a('spy_row_queue_state'),14) == start[0]+bytes([start[2]])
            assert emu.memory('SRAM',a('spy_packed_rows'),406) == start[1]
            lut = palette_lut(raw[16:48],raw[6])
            assert emu.memory('SRAM',0x900,1025) == lut
            emu.command('VIDEO_BEAM ENABLE')
            previous = None
            native_pixels = bytearray()
            checked = 0
            for y,row in enumerate(models):
                if not check_pixels and y % 8 and y != 239:
                    continue
                emu.command(f'RASTER_BREAK SET {y+9} 1776')
                emu.wait()
                beam = emu.command('VIDEO_BEAM READ 0 1820')
                if previous is not None:
                    assert beam['line_start_abs']-previous[1] == (y-previous[0])*1820
                previous = y,beam['line_start_abs']
                assert emu.memory('SRAM',a('spy_row_queue_state'),14) == row['state']+bytes([row['left']]), (path.name,y,'Stream metadata')
                assert emu.memory('SRAM',a('spy_packed_rows'),406) == row['buffer'], (path.name,y,'Stream bytes/ownership')
                regs = emu.command('READ_REGS')['regs']
                assert regs[21] == row['remaining'] and regs[30] | regs[31] << 8 == row['pointer']
                if check_pixels:
                    assert row['source_y'] == y, 'Original row missed its display deadline'
                    pal = raw[546+y//16*4:550+y//16*4]
                    logical = expected(expand(packets[y]),pal,raw[16:48],raw[6])
                    expanded = bytes(v for x,v in enumerate(logical) for _ in range(WIDTHS[x % 8]))
                    assert bytes(beam['pixels'][299:1771]) == expanded, (path.name,bank,rotation,y,'Original field pixels')
                    offsets = [sum(WIDTHS[:i]) for i in range(8)]
                    native_pixels.extend(beam['pixels'][299+(x//8)*46+offsets[x % 8]] for x in range(256))
                    pixels += 256
                checked += 1
            emu.command('RASTER_BREAK CLEAR')
            stop('spy_video_queue')
            assert emu.memory('SRAM',a('spy_row_queue_state'),14) == final+bytes([models[-1]['left']])
            assert emu.memory('SRAM',0x100,2048) == source and emu.memory('SRAM',0x900,1025) == lut
            assert emu.memory('SPIRAM',base,len(raw)) == raw
            if check_pixels:
                assert models[-1]['left'] == 0 and final[9] == 0 and final[12] == 0
                assert models[-1]['prefixes'] == 237 and models[-1]['received'] == sum(len(p) for p in packets[2:])
                if bank == 0 and rotation == 0:
                    write_if_changed(directory/'native-first-field.bin',bytes(native_pixels))
                    from PIL import Image
                    rgb = bytes(v for c in native_pixels for v in ((c & 7)*255//7,((c >> 3) & 7)*255//7,(c >> 6)*85))
                    Image.frombytes('RGB',(256,240),rgb).save(directory/'native-first-field.png')
            results.append(dict(source=str(path.relative_to(ROOT)),bank=bank,rotation=rotation,unsupported_emphasis=False,
                checked_rows=checked,original_pixels_checked=check_pixels,prefixes=models[-1]['prefixes'],received_bytes=models[-1]['received'],
                final_unarmed_rows=models[-1]['left'],last_displayed_source_row=models[-1]['source_y'],
                porch_body_bytes=models[-1]['porch_received'],
                wrong_source_rows=sum(r['source_y'] != y for y,r in enumerate(models)),
                original_pixel_sha256=sha256(native_pixels).hexdigest() if check_pixels else None))
        print(f'PASS: autonomous queue stream {path.stem} bank{bank} slot{rotation}',flush=True)
    assert hashes == {p:h(ROOT/p) for p in paths} and deps == {p:h(p) for p in deps}
    report = dict(passed=True,scope=__doc__,sources=hashes,dependencies=deps,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        results=results,cases=len(results),original_pixel_checks=pixels,active_prefix_arming_implemented=True,
        first_field_verified_in_one_captured_scene=True,continuous_original_scene_updates_implemented=False,
        all_scene_streaming_qualified=False,palette_band_updates_implemented=False,production_deadline_qualified=False,
        physical_board_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('emulator','kernel','packrom'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--quick',action='store_true')
    main(p.parse_args())
