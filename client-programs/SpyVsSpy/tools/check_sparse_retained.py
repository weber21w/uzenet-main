#!/usr/bin/env python3
"""Verify native retained packets, field masks and selective image recomposition.

The host supplies original old/new NT/OAM/controls, not packets or dirty masks.
Native initialization builds the retained image and previous-source snapshot;
native update derives a field mask, updates selected cells/rows and advances
history. Result packets/selectors/admission match the independent source model.
This is retained image production, not incremental raster publication/gameplay.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from check_fat import build, write_memory
from check_sparse import reference_line, packed
from check_sparse_dirty import cases
from mainloop_oracle import WorkEmulator
from mux_native_inputs import corpus
from rom import ROOT, Rom, source_rom, chr_pixels, write_if_changed
from sparse_format import unpack

BASE, SLOTS, OLD_NT, OLD_OAM, END, DIRTY = 0x20000, 0x20020, 0x27820, 0x28020, 0x28120, 0x1e640


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    frames, bindings, rom_hash = corpus(args.reference)
    pairs = cases(frames)
    if args.limit:
        pairs = pairs[:args.limit]
    tiles = chr_pixels(Rom.read(source_rom()).chr)
    def picture(frame):
        ppu = bytearray(16384)
        ppu[0x2000:0x2800] = frame['video'][:2048]
        ppu[0x3f00:0x3f20] = frame['video'][2048:2080]
        return ppu
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/sparse_retained.S', 'src/sparse_decode.S', 'src/sparse_dirty_field.S',
               'src/sparse_patch_row.S', 'src/sparse_oam_cell.S', 'src/sparse_row_admit.S',
               'src/sparse_oam_line.S', 'src/sparse_encode.S', 'tests/sparse_retained_fixture.S', str(kernel))
    elf, syms = build(args, 'sparse-retained', sources, ('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    directory = elf.parent
    info = directory/'fixture.properties'
    write_if_changed(info, 'name=Spy retained image test\nauthor=Uzebox port project\nyear=2026\nspiram=4\n'
                     +'dependency='+str(ROOT/'data/SpyVsSpy.dat')+'\n')
    subprocess.run([str(Path(args.packrom).resolve()), str(elf.with_suffix('.hex')), str(elf.with_suffix('.uze')), str(info)],
                   cwd=ROOT/'default', check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    assert elf.with_suffix('.uze').read_bytes()[0x199] == 4
    paths = (*sources, 'src/sparse_retained.h', 'src/sparse_dirty_field.h', 'src/sparse_dirty.h',
             'src/sparse_admit.h', 'src/sparse_config.h', 'src/sparse_line.S', 'src/resident_state.h',
             'src/ppu_config.h', 'src/storage_config.h', 'tests/mux_foreground_fixture.S',
             'tools/check_sparse_retained.py', 'tools/check_sparse_dirty.py', 'tools/check_sparse.py',
             'tools/check_fat.py', 'tools/mainloop_oracle.py', 'tools/emulator.py', 'tools/rom.py',
             'tools/mux_native_inputs.py', 'tools/sparse_format.py', 'data/SpyVsSpy.dat',
             'data/storage.inc', 'data/stream/config.inc', 'data/sparse/pair-encode.bin', 'data/sparse/pair-vertices.bin')
    hashes = {p: h(ROOT/p) for p in paths}
    run = directory/'run'
    run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():
        (run/'coderom.bin').symlink_to('/dev/null')
    a = lambda n: syms[n] & 65535
    guards = [(a('mux_hot_guard'), bytes((i*37+19) & 255 for i in range(416))),
              (a('mux_audio_guard'), bytes((i*43+7) & 255 for i in range(24))),
              (a('__bss_end'), bytes((i*17+39) & 255 for i in range(0x400-a('__bss_end')))),
              (0x400+278, bytes((i*53+17) & 255 for i in range(0x1000-0x400-278)))]
    results, decoder_results, errors = [], [], []
    with WorkEmulator(args.emulator, elf.with_suffix('.uze'), run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}')
            emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        def invoke(kind, cpu, method=0):
            stop('mux_prepare_run')
            write_memory(emu, 'SRAM', a('mux_prepare_kind'), bytes([kind, *cpu[:2], 0]))
            write_memory(emu, 'SRAM', a('retained_method'), bytes([method]))
            target = 'spy_sparse_decode' if method else ('spy_sparse_retained_init' if kind == 0 else 'spy_sparse_retained_update')
            stop(target)
            emu.commands(f'WRITE_REG R{r} {(r*37+kind*13+method*17)&255}' for r in (*range(2, 18), 28, 29))
            before = emu.command('READ_REGS')
            return_pc = int.from_bytes(emu.memory('SRAM', (before['sp']+1) & 4095, 2), 'big')
            emu.command(f'RUN_TO {return_pc}')
            emu.wait()
            after = emu.command('READ_REGS')
            assert all(before['regs'][r] == after['regs'][r] for r in (*range(1, 18), 28, 29))
            assert after['sp'] == before['sp']+2
            stop('mux_prepare_done')
            for address, data in guards:
                assert emu.memory('SRAM', address, len(data)) == data, ('SRAM guard', hex(address))
            return after['regs'][24], after['regs'][22] | after['regs'][23] << 8, after['cycle']-before['cycle']
        def source(frame):
            write_memory(emu, 'SPIRAM', 0x15000, frame['video'])
            write_memory(emu, 'SRAM', a('spy_sparse_oam'), frame['cpu'][0x200:0x300])
        def verify(frame, image):
            header = bytearray(32)
            header[:7] = b'SRTP'+bytes([1, *frame['cpu'][:2]])
            header[8], header[10] = 240, 128
            assert image[:32] == header, 'retained header'
            ppu = picture(frame)
            for y in range(240):
                flags, pal, admitted, _ = reference_line(tiles, frame['cpu'], ppu, y)
                packet = packed(flags)
                row = image[32+y*128:32+(y+1)*128]
                assert row[:len(packet)] == packet and row[100:118] == pal+bytes([admitted, len(packet)]), (y, 'retained packet/metadata')
                assert unpack(packet) == bytes(b & 15 for b in flags)
            assert image[OLD_NT-BASE:OLD_OAM-BASE] == frame['video'][:2048]
            assert image[OLD_OAM-BASE:] == frame['cpu'][0x200:0x300]
        stop('mux_prepare_ready')
        write_memory(emu, 'SPIRAM', 0, bytes((i*53+19) & 255 for i in range(0x40000)))
        write_memory(emu, 'SPIRAM', 0, (ROOT/'data/SpyVsSpy.dat').read_bytes())
        for address, data in guards:
            write_memory(emu, 'SRAM', address, data)
        for name, old, new in pairs:
            source(old)
            before = bytearray(emu.memory('SPIRAM', 0, 0x40000))
            status, count, init_cycles = invoke(0, old['cpu'])
            assert status == 0 and count == 240, (name, 'init', status, count)
            initial = emu.memory('SPIRAM', BASE, END-BASE)
            verify(old, initial)
            before[BASE:END] = initial
            assert emu.memory('SPIRAM', 0, 0x40000) == before
            source(new)
            before = bytearray(emu.memory('SPIRAM', 0, 0x40000))
            status, count, update_cycles = invoke(1, new['cpu'])
            assert status == 0, (name, 'update', status)
            actual = emu.memory('SPIRAM', BASE, END-BASE)
            masks = emu.memory('SPIRAM', DIRTY, 960)
            assert count == sum(masks[y*4:y*4+4] != bytes(4) for y in range(240))
            verify(new, actual)
            for y in range(240):
                old_row, new_row = initial[32+y*128:32+(y+1)*128], actual[32+y*128:32+(y+1)*128]
                if masks[y*4:y*4+4] == bytes(4):
                    assert new_row == old_row, (name, y, 'unchanged slot was written')
                else:
                    n = new_row[117]
                    assert new_row[n:100] == old_row[n:100] and new_row[118:] == old_row[118:], (name, y, 'slot padding')
            before[BASE:END], before[DIRTY:DIRTY+960] = actual, masks
            assert emu.memory('SPIRAM', 0, 0x40000) == before, (name, 'SPI outside retained arena/map')
            archive = directory/'fields'/(name+'.retained')
            write_if_changed(archive, actual)
            results.append(dict(name=name, rows_checked=480, pixel_comparison_pairs=61440, updated_rows=count,
                                init_cycles=init_cycles, update_cycles=update_cycles,
                                archive=str(archive.relative_to(ROOT)), archive_sha256=h(archive), dirty_map_sha256=sha256(masks).hexdigest()))
            print(f'PASS: native retained image {name}: {count} rows, {update_cycles} update clocks', flush=True)
        # In-place overlap and every pair code, with FG at left/right edges.
        spi_before = emu.memory('SPIRAM', 0, 0x40000)
        for mask in (0xffff, 0xffff0000, 0x55555555, 0xaaaaaaaa):
            for start in (0, 64, 128, 192):
                packet = bytearray(mask.to_bytes(4, 'little'))
                i = 0
                for cell in range(32):
                    if mask >> cell & 1:
                        packet += bytes((start+i+j) & 255 for j in range(4))
                        i += 4
                    else:
                        packet += bytes([0x1f, 0xe0])
                initial = packet+bytes([0xa7])*(278-len(packet))
                write_memory(emu, 'SRAM', 0x400, initial)
                status, _, cycles = invoke(1, bytes([len(packet), 0]), 1)
                assert status == 0 and emu.memory('SRAM', 0x400, 256) == unpack(packet)
                assert emu.memory('SRAM', 0x500, 22) == initial[256:]
                decoder_results.append(dict(mask=mask, first_code=start, cycles=cycles))
        for length in (0, 1, 4, 67, 69, 99, 101, 255, 68, 70, 100):
            for mask in (0, 1, 0xffff, 0x1ffff, 0xffffffff):
                if mask.bit_count() <= 16 and length == 68+mask.bit_count()*2:
                    continue
                initial = mask.to_bytes(4, 'little')+bytes([0xa7])*274
                write_memory(emu, 'SRAM', 0x400, initial)
                status, _, cycles = invoke(1, bytes([length, 0]), 1)
                assert status == 1 and emu.memory('SRAM', 0x400, 278) == initial
                errors.append(dict(kind='packet-geometry', length=length, mask=mask, cycles=cycles))
        assert emu.memory('SPIRAM', 0, 0x40000) == spi_before
        # A missing retained header rejects before any SPI writes.
        write_memory(emu, 'SPIRAM', BASE, bytes(4))
        spi_before = emu.memory('SPIRAM', 0, 0x40000)
        status, _, cycles = invoke(1, new['cpu'])
        assert status == 1 and emu.memory('SPIRAM', 0, 0x40000) == spi_before
        errors.append(dict(kind='missing-header', cycles=cycles))
    assert hashes == {p: h(ROOT/p) for p in hashes} and all(h(p) == v for p, v in bindings.items())
    report = dict(passed=True, scope=__doc__, sources=hashes, bindings={str(p): v for p, v in bindings.items()},
                  rom_sha256=rom_hash, fixture_elf_sha256=h(elf), fixture_uze_sha256=h(elf.with_suffix('.uze')),
                  properties_sha256=h(info), cases=len(results), rows_checked=len(results)*480,
                  source_pixel_comparison_pairs=len(results)*61440, results=results, decoder_cases=decoder_results,
                  errors=errors, output_base=BASE, output_end=END, dirty_map_base=DIRTY,
                  minimum_addressable_spi_bytes=END, fixture_spi_banks=4,
                  host_packets_supplied=False, host_dirty_masks_supplied=False,
                  native_retained_image_updates_implemented=True, incremental_field_publication_implemented=False,
                  production_deadline_qualified=False, full_game_fit_qualified=False, gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'), json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel', 'packrom', 'emulator'):
        p.add_argument('--'+name, required=True)
    p.add_argument('--avr-prefix', default='avr-')
    p.add_argument('--reference', default=str(ROOT/'data/reference'))
    p.add_argument('--limit', type=int)
    main(p.parse_args())
