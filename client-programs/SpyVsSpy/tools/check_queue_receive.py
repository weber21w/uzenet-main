#!/usr/bin/env python3
"""Verify pixel-time SPI reception, publication and display of one armed row.

Two source rows are preloaded; a third is armed through native queue APIs.
Later prefixes are not armed, so this does not qualify whole-field streaming.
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
from check_spi_pipeline import trace
from emulator import Emulator
from generate_sparse_scanline import WIDTHS
from repeat_frame_format import BASE,STRIDE,rows
from repeat_format import expand
from rom import ROOT,write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def slots(packet):
    return 2*int.from_bytes(packet[8:12],'little').bit_count() if packet[:4] == b'\xff'*4 else 0


def main(args):
    args.fixture_name = 'queue-receive'
    directory,elf,symbols,dependencies = build(args)
    a = lambda n: symbols[n] & 65535
    archives = sorted((ROOT/'data/tests/sparse-repeat-frame/fields').glob('*.bin'))
    assert len(archives) == 23
    paths = ('tools/check_queue_receive.py','tools/build_queue_video.py','tools/generate_queue_scanline.py',
        'tools/generate_repeat_rx_scanline.py','tools/generate_repeat_scanline.py','tools/generate_packed_scanline.py',
        'tools/generate_sparse_scanline.py','tools/check_sparse.py','tools/check_sparse_pixel_kernel.py','tools/check_spi_pipeline.py',
        'tools/check_fat.py','tools/emulator.py','tools/repeat_frame_format.py','tools/repeat_format.py','tools/sparse_format.py',
        'tools/nes_colors.py','tools/title_assets.py','data/sparse/pair-vertices.bin','data/sparse/palette-indices.bin',
        'data/stream/nes-dac.bin',*(str(p.relative_to(ROOT)) for p in archives))
    hashes = {p:h(ROOT/p) for p in paths}
    deps = {str(p):h(p) for p in dependencies}
    cases = []
    for index,path in enumerate(archives[:1] if args.quick else archives):
        raw = path.read_bytes()
        packets = [p for p,pal in rows(raw,2)]
        y = max((y for y in range(238) if y % 16 <= 13),key=lambda y:(slots(packets[y])+slots(packets[y+1]),len(packets[y+2])))
        n = len(packets[y+2])
        for bank in (0,1):
            for partial in (0,n-1,n):
                cases.append((path,bank,y,partial,(index+bank) % 3,False))
    critical = next(p for p in archives if p.stem == 'maximum-line-capacity')
    # This original triple has 62 slots in row0 and a 62-byte third packet:
    # three porch bytes leave59 pixel-time bytes, ending in cell29 before publication in cell31.
    for rotation in range(3):
        for remaining in ((62,) if args.quick else range(63)):
            cases.append((critical,rotation % 2,6,62-remaining,rotation,remaining == 62))
    source = bytes((i*73+19) & 255 for i in range(2048))
    initial = bytes((i*53+19) & 255 for i in range(406))
    lut_seed = bytes((i*53+7) & 255 for i in range(1025))
    results = []
    pixels = 0
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    for number,(path,bank,y,partial,rotation,timed) in enumerate(cases):
        raw = path.read_bytes()
        packets = [p for p,pal in rows(raw,2)][y:y+3]
        lengths = [0]*3
        mapping = { (rotation+i) % 3:i for i in range(3) }
        writer = (rotation+2) % 3
        for physical,index in mapping.items():
            lengths[physical] = len(packets[index])
        with Emulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
            def stop(label):
                emu.command(f'RUN_TO {symbols[label]//2}')
                emu.wait()
                assert emu.command('READ_REGS')['pc'] & 0x7fff == symbols[label]//2

            stop('field_video_ready')
            write_memory(emu,'SRAM',0x100,source)
            write_memory(emu,'SRAM',0x900,lut_seed)
            write_memory(emu,'SRAM',a('spy_packed_rows'),initial)
            write_memory(emu,'SRAM',a('field_video_frame'),bytes([bank,y]))
            write_memory(emu,'SRAM',a('field_video_receive'),bytes([1,partial,rotation]))
            base = BASE+STRIDE*bank
            write_memory(emu,'SPIRAM',base,raw)
            if raw[6] & 224:
                stop('field_video_done')
                assert emu.memory('SRAM',a('field_video_status'),1) == b'\1'
                assert emu.memory('SRAM',0x900,1025) == lut_seed
                assert emu.memory('SRAM',a('spy_packed_rows'),406) == initial
                results.append(dict(source=str(path.relative_to(ROOT)),bank=bank,rotation=rotation,unsupported_emphasis=True))
                continue
            stop('field_video_armed')
            lut = palette_lut(raw[16:48],raw[6])
            assert emu.memory('SRAM',0x900,1025) == lut
            pal = raw[546+y//16*4:550+y//16*4]
            working = bytearray(initial)
            for physical,index in mapping.items():
                count = partial if index == 2 else len(packets[index])
                working[physical*128:physical*128+count] = packets[index][:count]
            working[384:400] = bytes(9+((pal[i//4] >> (i % 4*2)) & 3) for i in range(16))
            working[400:404] = pal
            remaining = len(packets[2])-partial
            pointer = a('spy_packed_rows')+128*writer+partial
            q = bytearray(struct.pack('<H',a('spy_packed_rows'))+bytes(lengths)+
                          bytes([(rotation+1) % 3,writer,1,rotation,1])+struct.pack('<H',pointer)+bytes([remaining]))
            assert emu.memory('SRAM',a('spy_row_queue_state'),13) == q
            assert emu.memory('SRAM',a('spy_packed_rows'),406) == working
            ready = [(rotation+1) % 3]
            displayed = rotation
            next_slot = None
            copied = partial
            published = None
            models = []
            for dy in range(240):
                if next_slot is not None:
                    assert ready.pop(0) == next_slot
                    displayed = next_slot
                    q[5] = (displayed+1) % 3
                porch = min(3,remaining) if q[9] == 1 else 0
                count = min(remaining,slots(packets[mapping[displayed]])+porch)
                copied += count
                remaining -= count
                if remaining == 0 and q[9] == 1:
                    ready.append(writer)
                    q[6] = (writer+1) % 3
                    q[9] = 0
                    published = dy
                q[7],q[8] = len(ready),displayed
                next_slot = ready[0] if ready else None
                expected_bytes = bytearray(working)
                expected_bytes[writer*128:writer*128+copied] = packets[2][:copied]
                models.append((bytes(q),bytes(expected_bytes),remaining,displayed,copied))
            emu.command('VIDEO_BEAM ENABLE')
            timing = None
            if timed:
                stop('spy_packed_draw_line')
                before = emu.command('READ_REGS')
                emu.commands(['MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
                emu.command('STEP_OUT')
                emu.wait()
                after = emu.command('READ_REGS')
                emu.command('MEM_TRACE DISABLE')
                assert before['regs'][21] == 59
                assert after['cycle']-before['cycle'] == 1479
                events = trace(emu)
                spi = [e for e in events if e['region'] == 'IO' and e['addr'] == 0x4e]
                assert len(spi) == 118 and all(e['mode'] == ('R' if i % 2 == 0 else 'W') for i,e in enumerate(spi))
                writes = [e for e in events if e['region'] == 'SRAM' and e['mode'] == 'W']
                data_writes = [e for e in writes if a('spy_packed_rows')+128*writer <= e['addr'] < a('spy_packed_rows')+128*(writer+1)]
                metadata = [e for e in writes if a('spy_row_queue_state') <= e['addr'] < a('spy_row_queue_state')+13]
                assert len(data_writes) == 59
                assert [e['addr']-a('spy_row_queue_state') for e in metadata] == [6,9,7]
                # Repeated cells call the shared five-pixel body; its return
                # addresses are the only additional SRAM writes in this draw.
                stack_writes = [e for e in writes if e['addr'] in (before['sp'] & 4095,(before['sp']-1) & 4095)]
                assert len(stack_writes) == 62 and len(writes) == 124, (before['sp'],len(stack_writes),len(writes),
                    sorted({e['addr'] for e in writes if e not in data_writes and e not in metadata}))
                assert max(e['abs_cycle'] for e in data_writes) < min(e['abs_cycle'] for e in metadata)
                timing = dict(draw_clocks=1479,last_packet_store=max(e['abs_cycle'] for e in data_writes)-before['cycle'],
                              first_metadata_store=min(e['abs_cycle'] for e in metadata)-before['cycle'])
            previous = None
            for dy in (*range(8),16,17,238,239):
                if not timed or dy:
                    emu.command(f'RASTER_BREAK SET {dy+9} 1776')
                    emu.wait()
                beam = emu.command('VIDEO_BEAM READ 0 1820')
                state,buffer,left,displayed,count = models[dy]
                logical = expected(expand(packets[mapping[displayed]]),pal,raw[16:48],raw[6])
                target = bytes(v for i,v in enumerate(logical) for _ in range(WIDTHS[i % 8]))
                assert bytes(beam['pixels'][299:1771]) == target, (number,dy,'Received row pixels')
                assert beam['pixels'][1771:1776] == [0]*5
                if previous is not None:
                    assert beam['line_start_abs']-previous[1] == (dy-previous[0])*1820
                previous = (dy,beam['line_start_abs'])
                assert emu.memory('SRAM',a('spy_row_queue_state'),13) == state, (number,dy,'Live publication metadata')
                assert emu.memory('SRAM',a('spy_packed_rows'),406) == buffer, (number,dy,'Receive bytes or ownership')
                regs = emu.command('READ_REGS')['regs']
                assert regs[21] == left and regs[30] | regs[31] << 8 == a('spy_packed_rows')+128*writer+count
                pixels += 256
            # Allow the final exit to persist the authoritative register state.
            emu.command('RASTER_BREAK CLEAR')
            stop('spy_video_queue')
            final = bytearray(models[-1][0])
            final[10:12] = struct.pack('<H',a('spy_packed_rows')+128*writer+copied)
            final[12] = remaining
            assert emu.memory('SRAM',a('spy_row_queue_state'),13) == final
            assert emu.memory('SRAM',0x100,2048) == source and emu.memory('SRAM',0x900,1025) == lut
            assert emu.memory('SPIRAM',base,len(raw)) == raw
            results.append(dict(source=str(path.relative_to(ROOT)),bank=bank,y=y,rotation=rotation,partial=partial,
                initial_remaining=len(packets[2])-partial,received_bytes=copied-partial,publication_row=published,
                completed=remaining == 0,unsupported_emphasis=False,timing=timing))
        if number % 24 == 0:
            print(f'PASS: pixel receive/publication {number+1}/{len(cases)}',flush=True)
    assert hashes == {p:h(ROOT/p) for p in paths} and deps == {p:h(p) for p in deps}
    report = dict(passed=True,scope=__doc__,sources=hashes,dependencies=deps,fixture_elf_sha256=h(elf),
        fixture_uze_sha256=h(elf.with_suffix('.uze')),results=results,cases=len(results),beam_pixels=pixels,
        pixel_receive_publication_implemented=True,received_packet_feeds_raster=True,one_armed_packet_only=True,
        register_receive_state_persisted_at_field_exit=True,active_prefix_arming_implemented=False,
        full_field_streaming_implemented=False,production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('emulator','kernel','packrom'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--quick',action='store_true')
    main(p.parse_args())
