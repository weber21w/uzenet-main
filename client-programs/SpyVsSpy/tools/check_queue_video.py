#!/usr/bin/env python3
"""Check native SPI preparation -> published slots -> pixel-time peek/commit.

The raster consumes three preloaded source rows then retains the last DISPLAY
slot on underrun. This verifies real handoff, not full-field SPI reception or
gameplay. The host supplies a published external field and selection arguments.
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
from check_repeat_view import view
from emulator import Emulator
from generate_sparse_scanline import WIDTHS
from repeat_frame_format import BASE,STRIDE,rows
from repeat_format import expand
from rom import ROOT,write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    directory,elf,symbols,dependencies = build(args)
    a = lambda n: symbols[n] & 65535
    archives = sorted((ROOT/'data/tests/sparse-repeat-frame/fields').glob('*.bin'))
    assert len(archives) == 23
    paths = ('tools/check_queue_video.py','tools/build_queue_video.py','tools/generate_queue_scanline.py',
        'tools/generate_repeat_rx_scanline.py','tools/generate_repeat_scanline.py','tools/generate_packed_scanline.py',
        'tools/generate_sparse_scanline.py','tools/check_repeat_view.py','tools/check_sparse.py',
        'tools/check_sparse_pixel_kernel.py','tools/check_fat.py','tools/emulator.py','tools/sparse_format.py',
        'tools/repeat_format.py','tools/repeat_frame_format.py','tools/nes_colors.py','tools/title_assets.py',
        'data/sparse/pair-vertices.bin','data/sparse/palette-indices.bin','data/stream/nes-dac.bin',
        *(str(p.relative_to(ROOT)) for p in archives))
    hashes = {p:h(ROOT/p) for p in paths}
    deps = {str(p):h(p) for p in dependencies}
    results = []
    pixels = 0
    source = bytes((i*73+19) & 255 for i in range(2048))
    seed = bytes((i*53+7) & 255 for i in range(1025))
    for path in (archives[:1] if args.quick else archives):
        raw = path.read_bytes()
        packets = list(rows(raw,2))
        y = max((y for y in range(238) if y % 16 <= 13),key=lambda y:sum(len(packets[y+s][0]) for s in range(3)))
        for field in (0,1):
            name = path.stem+'-'+str(field)
            run = directory/name
            run.mkdir(parents=True,exist_ok=True)
            dump = run/'coderom.bin'
            if not dump.exists():
                dump.symlink_to('/dev/null')
            with Emulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
                def stop(label):
                    emu.command(f'RUN_TO {symbols[label]//2}')
                    emu.wait()
                    assert emu.command('READ_REGS')['pc'] & 0x7fff == symbols[label]//2

                stop('field_video_ready')
                write_memory(emu,'SRAM',0x100,source)
                write_memory(emu,'SRAM',0x900,seed)
                initial = bytes((i*53+19) & 255 for i in range(406))
                write_memory(emu,'SRAM',a('spy_packed_rows'),initial)
                old_queue = bytes([0x97])*13
                write_memory(emu,'SRAM',a('spy_row_queue_state'),old_queue)
                write_memory(emu,'SRAM',a('field_video_cache'),bytes([0x97])*96)
                write_memory(emu,'SRAM',a('field_video_frame'),bytes([field,y]))
                base = BASE+STRIDE*field
                write_memory(emu,'SPIRAM',base,raw)
                stale = bytes([0x2d])*32
                write_memory(emu,'SPIRAM',0x15800,stale)
                if raw[6] & 224:
                    stop('field_video_done')
                    assert emu.memory('SRAM',a('field_video_status'),1) == b'\1'
                    assert emu.memory('SRAM',0x900,1025) == seed
                    assert emu.memory('SRAM',a('spy_packed_rows'),406) == initial
                    assert emu.memory('SRAM',a('spy_row_queue_state'),13) == old_queue
                    results.append(dict(name=name,source=str(path.relative_to(ROOT)),field=field,rows=0,unsupported_emphasis=True))
                    continue
                stop('field_video_armed')
                assert emu.memory('SRAM',a('field_video_cache'),96) == view(raw)
                lut = palette_lut(raw[16:48],raw[6])
                assert emu.memory('SRAM',0x900,1025) == lut
                working = bytearray(initial)
                lengths = []
                for slot in range(3):
                    packet = packets[y+slot][0]
                    lengths.append(len(packet))
                    working[slot*128:slot*128+len(packet)] = packet
                pal = raw[546+y//16*4:550+y//16*4]
                working[384:400] = bytes(9+((pal[i//4] >> (i % 4*2)) & 3) for i in range(16))
                working[400:404] = pal
                assert emu.memory('SRAM',a('spy_packed_rows'),406) == working
                q = bytearray(struct.pack('<H',a('spy_packed_rows'))+bytes(lengths)+bytes([1,0,2,0,0])+
                    struct.pack('<H',a('spy_pair_row2')+lengths[2])+b'\0')
                assert emu.memory('SRAM',a('spy_row_queue_state'),13) == q
                emu.command('VIDEO_BEAM ENABLE')
                previous = None
                for dy in (0,1,2,3,16,17,238,239):
                    # Stop before the next row's commit, which starts in the
                    # previous line's black tail. The current row has ended.
                    emu.command(f'RASTER_BREAK SET {dy+9} 1780')
                    emu.wait()
                    beam = emu.command('VIDEO_BEAM READ 0 1820')
                    packet = packets[y+min(dy,2)][0]
                    logical = expected(expand(packet),pal,raw[16:48],raw[6])
                    target = bytes(v for i,v in enumerate(logical) for _ in range(WIDTHS[i % 8]))
                    assert bytes(beam['pixels'][299:1771]) == target, (name,dy,'Queued pixel handoff')
                    assert beam['pixels'][1771:1780] == [0]*9
                    if previous is not None:
                        assert beam['line_start_abs']-previous[1] == (dy-previous[0])*1820
                    previous = (dy,beam['line_start_abs'])
                    if dy == 1:
                        q[5],q[7],q[8] = 2,1,1
                    elif dy >= 2:
                        q[5],q[7],q[8] = 0,0,2
                    actual_queue = emu.memory('SRAM',a('spy_row_queue_state'),13)
                    assert actual_queue == q, (name,dy,'Queued ownership',actual_queue.hex(),q.hex(),emu.command('READ_REGS'))
                    assert emu.memory('SRAM',a('spy_packed_rows'),406) == working
                    pixels += 256
                assert emu.memory('SRAM',0x100,2048) == source
                assert emu.memory('SRAM',0x900,1025) == lut
                assert emu.memory('SRAM',a('field_video_cache'),96) == view(raw)
                assert emu.memory('SPIRAM',base,len(raw)) == raw
                assert emu.memory('SPIRAM',0x15800,32) == stale
                results.append(dict(name=name,source=str(path.relative_to(ROOT)),field=field,source_y=y,rows=8,
                    packet_bytes=lengths,unsupported_emphasis=False))
            print(f'PASS: native SPI queue/pixel handoff {name}',flush=True)
    assert hashes == {p:h(ROOT/p) for p in paths} and deps == {p:h(p) for p in deps}
    report = dict(passed=True,scope=__doc__,sources=hashes,dependencies=deps,fixture_elf_sha256=h(elf),
        fixture_uze_sha256=h(elf.with_suffix('.uze')),results=results,native_preparations=len(results),beam_pixels=pixels,
        preloaded_packets=3,packet_storage_bytes=384,producer_alias_bytes=278,queue_state_bytes=13,
        source_ram_bytes_preserved=2048,lut_bytes_preserved=1025,peek_placed_between_pixel_writes=True,
        native_spi_queue_slots_feed_raster=True,ownership_and_underrun_verified=True,
        active_packet_framing_implemented=False,active_publication_implemented=True,active_publication_exercised=False,
        full_field_spi_streaming_implemented=False,production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for key in ('emulator','kernel','packrom'):
        p.add_argument('--'+key,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--quick',action='store_true')
    main(p.parse_args())
