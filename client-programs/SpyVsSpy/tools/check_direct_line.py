#!/usr/bin/env python3
"""Check direct SPI 2bpp BG / resident 4bpp FG rows against original pixels.

The fixture prepares and draws one row. It does not establish a full-field
foreground cache, continuous palette/metadata updates, gameplay or deadlines.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build,write_memory
from check_sparse import palette_lut
from check_sparse_pixel_kernel import cases as pixel_cases,expected
from check_spi_pipeline import trace
from check_repeat_rx_cadence import trace as logic_trace
from emulator import Emulator
from generate_direct_scanline import generate
from generate_sparse_scanline import WIDTHS
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def split(packet,seed):
    result = bytearray(seed)
    result[128:128+len(packet)] = packet
    mask = int.from_bytes(packet[:4],'little')
    cursor = 4
    for cell in range(32):
        fg = bool(mask >> cell & 1)
        n = 4 if fg else 2
        data = packet[cursor:cursor+n]
        cursor += n
        result[cell*4:cell*4+4] = data if fg else bytes(4)
        result[192+cell*2:194+cell*2] = bytes(2) if fg else data
    assert cursor == len(packet)
    return bytes(result)


def vectors():
    for name,row,pal,colors,mask,source in pixel_cases():
        yield name,row,pal,colors,mask,source,[(name,0)],len(row),True
    masks = {0,0xffff,0xffff0000,0x55555555,0xaaaaaaaa,*[1 << x for x in range(32)]}
    for mask in sorted(masks):
        body = b''.join(bytes((cell*37+i*73) & 255 for i in range(4 if mask >> cell & 1 else 2)) for cell in range(32))
        row = mask.to_bytes(4,'little')+body
        yield f'mask-{mask:08x}',row,bytes([0xe4])*4,bytes((i*17+7) & 63 for i in range(32)),30,None,[],len(row),True
    unique = {}
    for path in sorted((ROOT/'data/tests/sparse-frame/fields').glob('*.bin')):
        raw = path.read_bytes()
        offsets = struct.unpack_from('<241H',raw,64)
        for y in range(240):
            key = (raw[606+offsets[y]:606+offsets[y+1]],raw[546+y//16*4:550+y//16*4],raw[16:48],raw[6])
            unique.setdefault(key,[]).append((str(path.relative_to(ROOT)),y))
    for i,((row,pal,colors,mask),locations) in enumerate(unique.items()):
        yield f'original-{i}',row,pal,colors,mask,locations[0][0],locations,len(row),True
    for count in range(256):
        if count < 68 or count > 100 or count % 2:
            yield f'invalid-length-{count}',bytes(68),bytes(4),bytes(32),30,None,[],count,False
    for mask in (0x1ffff,0xffffffff):
        yield f'invalid-mask-{mask:08x}',mask.to_bytes(4,'little')+bytes(96),bytes(4),bytes(32),30,None,[],100,False
    for count in range(70,101,2):
        yield f'invalid-span-{count}',bytes(100),bytes(4),bytes(32),30,None,[],count,False


def main(args):
    write_if_changed(ROOT/'data/sparse/direct-scanline.inc',generate())
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/direct_split.S','src/sparse_palette.S','src/sparse_prefetch.S','src/apu_inline.S',
               'tests/direct_line_fixture.S',str(kernel))
    elf,symbols = build(args,'direct-line',sources,('-I..','-I'+str(kernel.parent),'-DF_CPU=28636360UL','-Wl,-Tdata=0x800900'))
    directory = elf.parent
    a = lambda n: symbols[n] & 65535
    rows = list(vectors())
    if args.limit:
        rows = rows[:args.limit]
    archives = sorted((ROOT/'data/tests/sparse-frame/fields').glob('*.bin'))
    paths = (*sources,'src/sparse_config.h','src/apu_inline.h','tools/check_direct_line.py',
        'tools/generate_direct_scanline.py','tools/generate_packed_scanline.py','tools/generate_repeat_scanline.py',
        'tools/generate_sparse_scanline.py','tools/check_sparse.py','tools/check_sparse_pixel_kernel.py','tools/check_fat.py',
        'tools/check_spi_pipeline.py','tools/check_repeat_rx_cadence.py','tools/emulator.py','tools/sparse_format.py','tools/nes_colors.py','tools/title_assets.py',
        'data/sparse/direct-scanline.inc','data/sparse/pair-vertices.bin','data/sparse/palette-indices.bin',
        'data/stream/nes-dac.bin',*(str(p.relative_to(ROOT)) for p in archives))
    hashes = {p:h(ROOT/p) for p in paths}
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    source = bytes((i*73+19) & 255 for i in range(2048))
    lut_seed = bytes((i*53+7) & 255 for i in range(1025))
    results = []
    pixels = 0
    with Emulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {symbols[label]//2}')
            emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == symbols[label]//2
        stop('direct_ready')
        emu.command('VIDEO_BEAM ENABLE')
        write_memory(emu,'SRAM',0x100,source)
        for number,(name,row,pal,colors,mask,path,locations,count,valid) in enumerate(rows):
            stop('direct_run')
            initial = bytearray((i*37+number) & 255 for i in range(278))
            initial[:len(row)] = row
            initial[256:272] = bytes((pal[i//4] >> (i % 4*2)) & 3 for i in range(16))
            write_memory(emu,'SRAM',a('direct_workspace'),initial)
            write_memory(emu,'SRAM',a('direct_lut'),lut_seed)
            write_memory(emu,'SRAM',a('direct_length'),bytes([count,mask]))
            write_memory(emu,'SPIRAM',0x15800,colors)
            external = bytes((i*73+number*17) & 255 for i in range(96))
            write_memory(emu,'SPIRAM',0x1e000,external)
            stop('spy_direct_split')
            emu.commands(f'WRITE_REG R{r} {(r*53+number*17) & 255}' for r in (*range(2,18),28,29))
            before = emu.command('READ_REGS')
            emu.command('STEP_OUT');emu.wait();after = emu.command('READ_REGS')
            assert all(before['regs'][r] == after['regs'][r] for r in (*range(1,18),28,29))
            assert after['regs'][24] == int(not valid)
            gold = split(row,initial) if valid else bytes(initial)
            assert emu.memory('SRAM',a('direct_workspace'),278) == gold, (name,'Native split')
            if not valid or mask & 224:
                stop('direct_done')
                assert emu.memory('SRAM',a('direct_status'),1) == b'\1'
                assert emu.memory('SRAM',a('direct_lut'),1025) == lut_seed
                assert emu.memory('SPIRAM',0x1e000,96) == external
                assert emu.memory('SRAM',0x100,2048) == source
                results.append(dict(name=name,valid_split=valid,unsupported_emphasis=bool(mask & 224),locations=locations))
                continue
            stop('direct_armed')
            assert emu.memory('SRAM',a('direct_lut'),1025) == palette_lut(colors,mask)
            assert emu.memory('SPIRAM',0x1e000,96) == gold[192:256]+external[64:]
            timings = {}
            all_events = []
            for label,cost in (('spy_direct_hsync',159),('spy_direct_prefix',75),('spy_direct_draw_line',1479)):
                stop(label)
                before = emu.command('READ_REGS')
                emu.commands(['MEM_TRACE CLEAR','MEM_TRACE ENABLE','LOGIC_TRACE MASK 4','LOGIC_TRACE CLEAR','LOGIC_TRACE ENABLE'])
                emu.command('STEP_OUT');emu.wait();after = emu.command('READ_REGS')
                emu.commands(['MEM_TRACE DISABLE','LOGIC_TRACE DISABLE'])
                logic = logic_trace(emu,'LOGIC_TRACE')
                assert after['cycle']-before['cycle'] == cost, (name,label,after['cycle']-before['cycle'],cost)
                events = trace(emu)
                all_events += events
                timings[label] = dict(clocks=cost,start=before['cycle'])
                if label == 'spy_direct_draw_line':
                    beam = emu.command('VIDEO_BEAM READ 0 2032')
                    start = before['cycle']-beam['line_start_abs']+2
                    assert 0 <= start and start+1477 <= 2032, (name,'No captured row boundary',start)
                    rgb = expected(row,pal,colors,mask)
                    expanded = bytes(v for x,v in enumerate(rgb) for _ in range(WIDTHS[x % 8]))
                    assert bytes(beam['pixels'][start:start+1472]) == expanded, (name,'Original beam pixels',[(i,a,b) for i,(a,b) in enumerate(zip(beam['pixels'][start:start+1472],expanded)) if a != b][:12])
                    assert beam['pixels'][start+1472:start+1477] == [0]*5
                    assert after['regs'][26] | after['regs'][27] << 8 == a('direct_workspace')+128
                    pixels += 256
            spi = [e for e in all_events if e['region'] == 'IO' and e['addr'] == 0x4e]
            starts = [e['abs_cycle'] for e in spi if e['mode'] == 'W']
            assert len(starts) == 64 and min(b-a for a,b in zip(starts,starts[1:])) >= 16
            foreground = int.from_bytes(row[:4],'little').bit_count()
            assert sum(e['mode'] == 'R' for e in spi) == 64-2*foreground
            assert not any(e['region'] == 'SRAM' and e['mode'] == 'W' and a('direct_workspace') <= e['addr'] < a('direct_workspace')+278 for e in all_events)
            stop('direct_done')
            assert not emu.memory('SRAM',a('direct_spi_status'),1)[0] & 64
            assert emu.memory('SRAM',0x100,2048) == source
            assert emu.memory('SRAM',a('direct_workspace'),278) == gold
            assert emu.memory('SRAM',a('direct_lut'),1025) == palette_lut(colors,mask)
            assert emu.memory('SPIRAM',0x1e000,96) == gold[192:256]+external[64:]
            results.append(dict(name=name,valid_split=True,unsupported_emphasis=False,locations=locations,
                mask=f'{int.from_bytes(row[:4],"little"):08x}',pixels=256,spi_byte_starts=64,
                minimum_spi_start_spacing=min(b-a for a,b in zip(starts,starts[1:])),
                foreground_cells=foreground,pixel_sha256=sha256(rgb).hexdigest(),timings=timings))
            if number % 64 == 0:
                print(f'PASS: direct SPI/SRAM row {number+1}/{len(rows)} {name}',flush=True)
    assert hashes == {p:h(ROOT/p) for p in paths}
    report = dict(passed=True,scope=__doc__,sources=hashes,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        cases=len(results),pixel_checks=pixels,results=results,direct_spi_bg_implemented=True,resident_4bpp_fg_implemented=True,
        source_ram_bytes_preserved=2048,palette_lut_bytes=1025,foreground_cell_capacity=16,
        full_field_streaming_implemented=False,full_field_foreground_cache_implemented=False,
        physical_board_qualified=False,physical_geometry_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')
    print('PASS: direct background bytes and resident foreground pixels; full-field preparation remains open',flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int)
    main(p.parse_args())
