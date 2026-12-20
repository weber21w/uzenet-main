#!/usr/bin/env python3
"""Verify fixed-pixel SPI background decoding overlapped with FG-cache writes.

Original rows are prepared natively. Interleaved source bytes are host transport
test vectors, not a production field planner. Full-field cache credit, active
publication, continuous scanlines and original sound controls remain open.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from check_direct_line import split,vectors
from check_fat import build,write_memory
from check_sparse import palette_lut
from check_sparse_pixel_kernel import expected
from check_spi_pipeline import trace
from generate_mux_scanline import generate
from generate_sparse_scanline import WIDTHS
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def transport(row,seed):
    mask = int.from_bytes(row[:4],'little')
    stream,received = bytearray(),bytearray()
    at = 4
    for cell in range(32):
        fg = mask >> cell & 1
        raw = row[at:at+(4 if fg else 2)]
        at += len(raw)
        dummy = bytes([(cell*37+seed) & 255,(cell*53+seed*17) & 255])
        value = (len(received)*73+seed*17+19) & 255
        if cell == 0:
            stream += dummy if fg else raw
        elif cell % 2:
            stream += (dummy if fg else raw)+bytes([value])
            received.append(value)
        elif fg:
            stream += bytes([value,dummy[1]])
            received.append(value)
        else:
            stream += raw
    for _ in range(4):
        value = (len(received)*73+seed*17+19) & 255
        stream.append(value);received.append(value)
    assert len(stream) == 84 and at == len(row)
    assert len(received) == 20+(mask & 0x55555554).bit_count()
    return bytes(stream),bytes(received)


def main(args):
    write_if_changed(ROOT/'data/sparse/mux-scanline.inc',generate())
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/direct_split.S','src/sparse_palette.S','src/sparse_prefetch.S','src/apu_inline.S',
        'tests/mux_line_fixture.S',str(kernel))
    elf,syms = build(args,'mux-line',sources,('-I..','-I'+str(kernel.parent),'-DF_CPU=28636360UL','-Wl,-Tdata=0x800400'))
    directory = elf.parent
    a = lambda n: syms[n] & 65535
    assert a('mux_lut') == 0x400
    rows = [r for r in vectors() if r[-1]]
    if args.limit:
        rows = rows[:args.limit]
    archives = sorted((ROOT/'data/tests/sparse-frame/fields').glob('*.bin'))
    paths = (*sources,'src/sparse_config.h','src/apu_inline.h','src/ppu_config.h','src/storage_config.h',
        'tools/check_mux_line.py','tools/generate_mux_scanline.py','tools/check_direct_line.py',
        'tools/generate_direct_scanline.py','tools/generate_packed_scanline.py','tools/generate_repeat_scanline.py',
        'tools/generate_sparse_scanline.py','tools/check_sparse.py','tools/check_sparse_pixel_kernel.py',
        'tools/check_spi_pipeline.py','tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py',
        'tools/sparse_format.py','tools/nes_colors.py','tools/title_assets.py','data/sparse/mux-scanline.inc',
        'data/sparse/pair-vertices.bin','data/sparse/palette-indices.bin','data/stream/nes-dac.bin',
        *(str(p.relative_to(ROOT)) for p in archives))
    hashes = {p:h(ROOT/p) for p in paths}
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    low = bytes((i*53+19) & 255 for i in range(768))
    lut_seed = bytes((i*37+7) & 255 for i in range(1025))
    receive_seed = bytes((i*29+13) & 255 for i in range(48))
    tail = bytes((i*17+11) & 255 for i in range(0x1000-a('__bss_end')))
    results = []
    profiled = set()
    pixels = received_bytes = 0
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        stop('mux_ready')
        write_memory(emu,'SRAM',0x100,low)
        write_memory(emu,'SRAM',a('__bss_end'),tail)
        emu.command('VIDEO_BEAM ENABLE')
        for number,(name,row,pal,colors,mask,source,locations,count,valid) in enumerate(rows):
            stream,rx = transport(row,number)
            stop('mux_run')
            initial = bytearray((i*37+number) & 255 for i in range(278))
            initial[:len(row)] = row
            initial[256:272] = bytes((pal[i//4] >> (i % 4*2)) & 3 for i in range(16))
            write_memory(emu,'SRAM',a('mux_workspace'),initial)
            write_memory(emu,'SRAM',a('mux_lut'),lut_seed)
            write_memory(emu,'SRAM',a('mux_receive'),receive_seed)
            write_memory(emu,'SRAM',a('mux_length'),bytes([count,mask]))
            write_memory(emu,'SPIRAM',0x15800,colors)
            external = stream+bytes((i*53+number) & 255 for i in range(32))
            write_memory(emu,'SPIRAM',0x1e000,external)
            if mask & 224:
                stop('mux_done')
                assert emu.memory('SRAM',a('mux_status'),1) == b'\1'
                assert emu.memory('SRAM',a('mux_lut'),1025) == lut_seed
                assert emu.memory('SRAM',a('mux_receive'),48) == receive_seed
                results.append(dict(name=name,unsupported_emphasis=True,locations=locations))
                continue
            stop('mux_armed')
            gold = bytearray(split(row,initial))
            cell_mask = int.from_bytes(row[:4],'little')
            compact = b''.join(gold[x*4:x*4+4] for x in range(32) if cell_mask >> x & 1)
            gold[:len(compact)] = compact
            assert emu.memory('SRAM',a('mux_workspace'),278) == gold
            assert emu.memory('SRAM',a('mux_lut'),1025) == palette_lut(colors,mask)
            profile = cell_mask not in profiled
            timings = {}
            all_events = []
            if profile:
                for label,cost in (('spy_mux_hsync',159),('spy_mux_prefix',75),('spy_mux_draw_line',1481)):
                    stop(label)
                    before = emu.command('READ_REGS')
                    emu.commands(['MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
                    emu.command('STEP_OUT');emu.wait()
                    after = emu.command('READ_REGS')
                    emu.command('MEM_TRACE DISABLE')
                    assert after['cycle']-before['cycle'] == cost, (name,label,after['cycle']-before['cycle'])
                    all_events += trace(emu)
                    timings[label] = cost
                profiled.add(cell_mask)
            else:
                stop('spy_mux_draw_line')
                before = emu.command('READ_REGS')
                stop('mux_porch')
                after = emu.command('READ_REGS')
                assert after['cycle']-before['cycle'] == 1481, (name,'Draw clocks')
                timings['spy_mux_draw_line'] = 1481
            beam = emu.command('VIDEO_BEAM READ 0 2032')
            start = before['cycle']-beam['line_start_abs']+2
            rgb = expected(row,pal,colors,mask)
            expanded = bytes(v for x,v in enumerate(rgb) for _ in range(WIDTHS[x % 8]))
            assert bytes(beam['pixels'][start:start+1472]) == expanded, (name,'Mux pixels',[(i,x,y) for i,(x,y) in enumerate(zip(beam['pixels'][start:start+1472],expanded)) if x != y][:12])
            assert beam['pixels'][start+1472:start+1477] == [0]*5
            assert after['regs'][26] | after['regs'][27] << 8 == a('mux_workspace')+len(compact)
            assert after['regs'][30] | after['regs'][31] << 8 == a('mux_receive')+len(rx)-1
            stop('mux_porch')
            if profile:
                emu.commands(['MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
            stop('mux_done')
            if profile:
                emu.command('MEM_TRACE DISABLE')
                all_events += trace(emu)
                writes = [e for e in all_events if e['region'] == 'IO' and e['addr'] == 0x4e and e['mode'] == 'W']
                assert len(writes) == 84 and min(b['abs_cycle']-a['abs_cycle'] for a,b in zip(writes,writes[1:])) >= 16
                data_writes = [e for e in all_events if e['mode'] == 'W' and e['region'] == 'SRAM' and a('mux_workspace') <= e['addr'] < a('mux_receive')+48]
                assert len(data_writes) == len(rx) and [e['addr'] for e in data_writes] == list(range(a('mux_receive'),a('mux_receive')+len(rx)))
            assert emu.memory('SRAM',a('mux_receive'),48) == rx+receive_seed[len(rx):], (name,'Refill bytes')
            assert emu.memory('SRAM',a('mux_workspace'),278) == gold
            assert emu.memory('SRAM',0x100,len(low)) == low
            assert emu.memory('SRAM',a('__bss_end'),len(tail)) == tail
            assert not emu.memory('SRAM',a('mux_spi_status'),1)[0] & 64
            assert emu.memory('SPIRAM',0x1e000,len(external)) == external
            pixels += 256;received_bytes += len(rx)
            results.append(dict(name=name,unsupported_emphasis=False,locations=locations,
                mask=f'{cell_mask:08x}',pixels=256,rgb_sha256=sha256(rgb).hexdigest(),
                received=len(rx),receive_sha256=sha256(rx).hexdigest(),spi_profiled=profile,timings=timings))
            if number % 128 == 0:
                print(f'PASS: mux pixels/refill {number+1}/{len(rows)} {name}',flush=True)
    assert hashes == {p:h(ROOT/p) for p in paths}
    report = dict(passed=True,scope=__doc__,sources=hashes,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        cases=len(results),results=results,pixel_checks=pixels,received_bytes=received_bytes,profiled_cell_masks=len(profiled),
        spi_bytes_per_row=84,maximum_receive_bytes=35,refill_overlapped_with_pixels=True,
        field_planner_implemented=False,cache_publication_implemented=False,continuous_field_timing_qualified=False,
        production_deadline_qualified=False,physical_board_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int)
    main(p.parse_args())
