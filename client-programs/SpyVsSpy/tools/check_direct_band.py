#!/usr/bin/env python3
"""Verify two native compact FG banks and original row pixels from those banks.

Every eight-row band fits 512 bytes by source sprite admission, irrespective of
distinct field tile count. The fixture stops between rows for checking; active
cache refill, continuous field timing, source scheduling and gameplay are open.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build,write_memory
from check_sparse import palette_lut
from check_sparse_pixel_kernel import expected
from check_spi_pipeline import trace
from direct_frame_format import BASE,CAPACITY,OFFSETS,MASKS,FOREGROUND,to_sparse
from generate_band_scanline import generate
from generate_sparse_scanline import WIDTHS
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def model(data,band,cache,seed):
    starts = struct.unpack_from('<9H',data,OFFSETS+band*16)
    body = data[FOREGROUND+starts[0]:FOREGROUND+starts[-1]]
    assert 0 <= len(body) <= 512
    result = bytearray(seed)
    result[:18] = data[OFFSETS+band*16:OFFSETS+band*16+18]
    result[:len(body)] = body
    masks = data[MASKS+band*32:MASKS+band*32+32]
    meta = b''.join(struct.pack('<H',cache+starts[i]-starts[0])+masks[i*4:i*4+4] for i in range(8))
    return bytes(result),meta,len(body)


def main(args):
    parent_path = ROOT/'data/tests/direct-frame/report.json'
    parent_hash = h(parent_path)
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and all(h(ROOT/p) == v for p,v in parent['sources'].items())
    write_if_changed(ROOT/'data/sparse/band-scanline.inc',generate())
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/direct_band.S','src/sparse_palette.S','src/sparse_prefetch.S','src/apu_inline.S',
        'tests/direct_band_fixture.S',str(kernel))
    elf,syms = build(args,'direct-band',sources,('-I..','-I'+str(kernel.parent),'-DF_CPU=28636360UL','-Wl,-Tdata=0x800100'))
    directory = elf.parent
    paths = (*sources,'src/direct_frame.h','src/sparse_config.h','src/ppu_config.h','src/storage_config.h',
        'src/apu_inline.h','tools/check_direct_band.py','tools/generate_band_scanline.py',
        'tools/generate_direct_scanline.py','tools/generate_repeat_scanline.py','tools/generate_packed_scanline.py',
        'tools/generate_sparse_scanline.py','tools/direct_frame_format.py','tools/check_sparse_pixel_kernel.py',
        'tools/check_sparse.py','tools/check_spi_pipeline.py','tools/check_fat.py','tools/mainloop_oracle.py',
        'tools/emulator.py','tools/sparse_format.py','tools/nes_colors.py','tools/title_assets.py',
        'data/sparse/band-scanline.inc','data/sparse/pair-vertices.bin','data/sparse/palette-indices.bin',
        'data/stream/nes-dac.bin')
    hashes = {p:h(ROOT/p) for p in paths}
    a = lambda n: syms[n] & 65535
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    loads,pixel_rows,errors = [],[],[]
    profiled_masks = set()
    pixel_count = 0
    frames = parent['results'][:args.limit] if args.limit else parent['results']
    seed = bytes((i*53+17) & 255 for i in range(1024))
    meta_seed = bytes((i*73+31) & 255 for i in range(96))
    tail = bytes((i*37+7) & 255 for i in range(0x1000-a('__bss_end')))
    guard = bytes(range(16))
    lut_seed = bytes((i*29+13) & 255 for i in range(1025))
    external = bytes((i*73+(i >> 8)*17+23) & 255 for i in range(0x20000))
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        stop('band_ready')
        write_memory(emu,'SPIRAM',0,external)
        write_memory(emu,'SRAM',a('band_guard'),guard)
        write_memory(emu,'SRAM',a('__bss_end'),tail)
        emu.command('VIDEO_BEAM ENABLE')

        def load(name,data,band,bank,status=0):
            stop('band_run')
            write_memory(emu,'SRAM',a('band_cache'),seed)
            write_memory(emu,'SRAM',a('band_meta'),meta_seed)
            write_memory(emu,'SRAM',a('band_lut'),lut_seed)
            write_memory(emu,'SRAM',a('band_kind'),bytes([0,band,bank,0,30]))
            stop('spy_direct_band')
            emu.commands(f'WRITE_REG R{r} {(r*37+band*17+bank*53) & 255}' for r in (*range(2,18),28,29))
            before = emu.command('READ_REGS')
            emu.command('STEP_OUT');emu.wait()
            after = emu.command('READ_REGS')
            assert after['regs'][24] == status, (name,band,bank,'Status',after['regs'][24],status)
            assert all(before['regs'][r] == after['regs'][r] for r in (*range(1,18),28,29))
            assert after['sp'] == before['sp']+2
            stop('band_done')
            actual_cache = emu.memory('SRAM',a('band_cache'),1024)
            actual_meta = emu.memory('SRAM',a('band_meta'),96)
            assert actual_cache[(1-bank)*512:(2-bank)*512] == seed[(1-bank)*512:(2-bank)*512]
            assert actual_meta[(1-bank)*48:(2-bank)*48] == meta_seed[(1-bank)*48:(2-bank)*48]
            assert emu.memory('SRAM',a('band_lut'),1025) == lut_seed
            assert emu.memory('SRAM',a('band_guard'),16) == guard
            assert emu.memory('SRAM',a('__bss_end'),len(tail)) == tail
            length = after['regs'][22] | after['regs'][23] << 8
            if not status:
                cache,meta,size = model(data,band,a('band_cache')+bank*512,seed[bank*512:bank*512+512])
                assert length == size
                assert actual_cache[bank*512:bank*512+512] == cache, (name,band,bank,'FG bank')
                assert actual_meta[bank*48:bank*48+48] == meta, (name,band,bank,'FG row metadata')
                loads.append(dict(name=name,band=band,bank=bank,bytes=size,clocks=after['cycle']-before['cycle']))
            else:
                assert length == 0
                if status == 1:
                    assert actual_cache == seed and actual_meta == meta_seed
                errors.append(dict(name=name,band=band,bank=bank,status=status,clocks=after['cycle']-before['cycle']))
            return actual_cache,actual_meta

        for frame in frames:
            data = (ROOT/frame['native_field']).read_bytes()
            assert h(ROOT/frame['native_field']) == frame['native_field_sha256']
            raw = to_sparse(data)
            assert sha256(raw).hexdigest() == frame['source_sha256']
            offsets = struct.unpack_from('<241H',raw,64)
            write_memory(emu,'SPIRAM',BASE,data)
            write_memory(emu,'SPIRAM',0x15800,raw[16:48])
            for band in range(30):
                chosen = band % 2
                for bank in (1-chosen,chosen):
                    cached,metadata = load(frame['name'],data,band,bank)
                if args.loader_only or raw[6] & 224:
                    continue
                pal = raw[546+band//2*4:550+band//2*4]
                stop('band_run')
                write_memory(emu,'SRAM',a('band_kind'),bytes([2,band,chosen,0,raw[6]]))
                write_memory(emu,'SRAM',a('band_palrow'),bytes((a('band_lut') >> 8)+((pal[i//4] >> (i % 4*2)) & 3) for i in range(16)))
                for row in range(8):
                    y = band*8+row
                    packet = raw[606+offsets[y]:606+offsets[y+1]]
                    pal = raw[546+y//16*4:550+y//16*4]
                    rgb = expected(packet,pal,raw[16:48],raw[6])
                    mask = int.from_bytes(packet[:4],'little')
                    profile = (mask,chosen) not in profiled_masks
                    timings = {}
                    events = []
                    if profile:
                        for label,cost in (('spy_band_hsync',159),('spy_band_prefix',75),('spy_band_draw_line',1479)):
                            stop(label)
                            before = emu.command('READ_REGS')
                            emu.commands(['MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
                            emu.command('STEP_OUT');emu.wait()
                            after = emu.command('READ_REGS')
                            emu.command('MEM_TRACE DISABLE')
                            assert after['cycle']-before['cycle'] == cost, (frame['name'],y,label,after['cycle']-before['cycle'])
                            events += trace(emu)
                            timings[label] = cost
                        profiled_masks.add((mask,chosen))
                        stop('band_row_drawn')
                    else:
                        stop('spy_band_draw_line')
                        before = emu.command('READ_REGS')
                        stop('band_row_drawn')
                        after = emu.command('READ_REGS')
                        assert after['cycle']-before['cycle'] == 1481  # draw + CS release
                        timings['spy_band_draw_line'] = 1479
                    beam = emu.command('VIDEO_BEAM READ 0 2032')
                    start = before['cycle']-beam['line_start_abs']+2
                    expanded = bytes(v for x,v in enumerate(rgb) for _ in range(WIDTHS[x % 8]))
                    assert bytes(beam['pixels'][start:start+1472]) == expanded, (frame['name'],y,'Band row pixels')
                    assert beam['pixels'][start+1472:start+1477] == [0]*5
                    current = metadata[chosen*48+row*6:chosen*48+row*6+6]
                    consumed = mask.bit_count()*4
                    assert after['regs'][26] | after['regs'][27] << 8 == int.from_bytes(current[:2],'little')+consumed
                    if profile:
                        io = [e for e in events if e['region'] == 'IO' and e['addr'] == 0x4e]
                        starts = [e['abs_cycle'] for e in io if e['mode'] == 'W']
                        assert len(starts) == 64 and min(b-a for a,b in zip(starts,starts[1:])) >= 16
                        assert sum(e['mode'] == 'R' for e in io) == 64-2*mask.bit_count()
                        assert not any(e['mode'] == 'W' and e['region'] == 'SRAM' and a('band_cache') <= e['addr'] < a('band_meta')+96 for e in events)
                    assert not emu.memory('IO',0x4d,1)[0] & 64
                    pixel_count += 256
                    pixel_rows.append(dict(name=frame['name'],y=y,bank=chosen,foreground_cells=mask.bit_count(),
                        rgb_sha256=sha256(rgb).hexdigest(),timings=timings,spi_profiled=profile))
                stop('band_done')
                assert emu.memory('SRAM',a('band_cache'),1024) == cached
                assert emu.memory('SRAM',a('band_meta'),96) == metadata
                assert emu.memory('SRAM',a('band_lut'),1025) == palette_lut(raw[16:48],raw[6])
                assert emu.memory('SRAM',a('band_guard'),16) == guard
            assert emu.memory('SPIRAM',BASE,len(data)) == data
            assert emu.memory('SPIRAM',0x10000,2048) == external[0x10000:0x10800]
            print(f"PASS: all compact FG bands {'and original row pixels' if not args.loader_only and not raw[6] & 224 else '(preparation only)'}, {frame['name']}",flush=True)

        for band in range(30,256):
            load('invalid-band',data,band,band % 2,1)
        # Fully occupied bands exercise the proven 512-byte limit without
        # relying on the current scene corpus to reach that limit.
        toy = bytearray(CAPACITY)
        for i in range(241):
            struct.pack_into('<H',toy,OFFSETS+i*2,min(i,8)*64)
        toy[FOREGROUND:FOREGROUND+512] = bytes((i*53+19) & 255 for i in range(512))
        for mask in (0xffff,0xffff0000,0x55555555):
            toy[MASKS:MASKS+32] = mask.to_bytes(4,'little')*8
            write_memory(emu,'SPIRAM',BASE,toy)
            for bank in (0,1):
                load(f'full-band-{mask:08x}',toy,0,bank)
        faults = []
        for name,index,value in (('end-outside',8,8193),('reversed',0,513),('over-capacity',8,516),
                                 ('row-descends',4,1),('row-over-64',7,440),('row-not-multiple-four',7,447)):
            bad = bytearray(toy)
            struct.pack_into('<H',bad,OFFSETS+index*2,value)
            faults.append((name,bad))
        for name,mask in (('mask-count-mismatch',0),('mask-over-16',0x1ffff)):
            bad = bytearray(toy)
            bad[MASKS+7*4:MASKS+8*4] = mask.to_bytes(4,'little')
            faults.append((name,bad))
        for name,bad in faults:
            write_memory(emu,'SPIRAM',BASE,bad)
            for bank in (0,1):
                load(name,bad,0,bank,2)
            assert emu.memory('SPIRAM',BASE,len(bad)) == bad
        # The upper bound itself is valid, including an empty final band.
        edge = bytearray(toy)
        for i in range(9):
            struct.pack_into('<H',edge,OFFSETS+i*2,8192)
        edge[MASKS:MASKS+32] = bytes(32)
        write_memory(emu,'SPIRAM',BASE,edge)
        for bank in (0,1):
            load('empty-at-upper-bound',edge,0,bank)
        final = emu.memory('SPIRAM',0,0x20000)
        assert final[:0x15800] == external[:0x15800]
        assert final[0x15820:BASE] == external[0x15820:BASE]
        assert final[BASE+CAPACITY:] == external[BASE+CAPACITY:]
    assert hashes == {p:h(ROOT/p) for p in hashes} and h(parent_path) == parent_hash
    report = dict(passed=True,scope=__doc__,sources=hashes,native_field_report_sha256=parent_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        fields=len(frames),valid_loads=len(loads),error_calls=len(errors),original_bands=len(frames)*30,
        loader_results=loads,error_results=errors,pixel_rows=pixel_rows,pixel_checks=pixel_count,
        profiled_cell_masks=len(profiled_masks),
        foreground_bank_bytes=512,foreground_banks=2,metadata_bytes_per_bank=48,
        source_spi_field_preserved=True,inactive_bank_preserved=True,call_saved_abi_preserved=True,
        row_hsync_clocks=159,row_prefix_clocks=75,row_draw_clocks=1479,
        active_cache_refill_implemented=False,continuous_field_scanout_qualified=False,
        physical_board_qualified=False,production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit or args.loader_only else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int)
    p.add_argument('--loader-only',action='store_true')
    main(p.parse_args())
