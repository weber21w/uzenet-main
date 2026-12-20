#!/usr/bin/env python3
"""Verify one-pass AVR field invalidation against source pixels and row detector.

Old/new source inputs are supplied; no dirty masks or row updates are supplied.
Native output must include every changed identity/opacity/ownership/selector,
equal all 240 existing native row-detector masks, and preserve source/guards.
The output map is not a raster plan or a complete gameplay timing qualification.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from check_fat import build, write_memory
from check_sparse import reference_line
from check_sparse_dirty import cases
from mainloop_oracle import WorkEmulator
from mux_native_inputs import corpus
from rom import ROOT, Rom, source_rom, chr_pixels, write_if_changed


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
    sources = ('src/sparse_dirty_field.S', 'src/sparse_dirty_row.S', 'tests/sparse_dirty_field_fixture.S', str(kernel))
    elf, syms = build(args, 'sparse-dirty-field', sources, ('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    paths = (*sources, 'src/sparse_dirty_field.h', 'src/sparse_dirty.h', 'src/sparse_config.h',
             'src/ppu_config.h', 'src/storage_config.h', 'tests/mux_foreground_fixture.S',
             'tools/check_sparse_dirty_field.py', 'tools/check_sparse_dirty.py', 'tools/check_sparse.py',
             'tools/check_fat.py', 'tools/mainloop_oracle.py', 'tools/emulator.py', 'tools/rom.py',
             'tools/mux_native_inputs.py', 'data/SpyVsSpy.dat')
    hashes = {p: h(ROOT/p) for p in paths}
    directory, results, rejections = elf.parent, [], []
    run = directory/'run'
    run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():
        (run/'coderom.bin').symlink_to('/dev/null')
    a = lambda n: syms[n] & 65535
    nt_base, oam_base, map_base = 0x11fc3, 0x12ff1, 0x1e63f
    guards = [(a('mux_hot_guard'), bytes((i*37+19) & 255 for i in range(416))),
              (a('mux_audio_guard'), bytes((i*43+7) & 255 for i in range(24))),
              (a('__bss_end'), bytes((i*17+39) & 255 for i in range(0x400-a('__bss_end')))),
              (0x400+112, bytes((i*53+17) & 255 for i in range(0x1000-0x400-112)))]
    with WorkEmulator(args.emulator, elf.with_suffix('.uze'), run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}')
            emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        def guarded():
            for address, data in guards:
                assert emu.memory('SRAM', address, len(data)) == data, ('SRAM guard', hex(address))
        def invoke(kind, new, target=map_base):
            stop('mux_prepare_run')
            write_memory(emu, 'SRAM', a('mux_prepare_kind'), bytes([kind, *new['cpu'][:2], 0]))
            write_memory(emu, 'SRAM', a('spy_sparse_dirty_target'), target.to_bytes(3, 'little'))
            write_memory(emu, 'SRAM', 0x400, bytes([0xc7])*112)
            stop('spy_sparse_dirty_field' if kind == 0 else 'spy_dirty_row_batch')
            emu.commands(f'WRITE_REG R{r} {(r*37+kind*13)&255}' for r in (*range(2, 18), 28, 29))
            before = emu.command('READ_REGS')
            return_pc = int.from_bytes(emu.memory('SRAM', (before['sp']+1) & 4095, 2), 'big')
            emu.command(f'RUN_TO {return_pc}')
            emu.wait()
            after = emu.command('READ_REGS')
            assert all(before['regs'][r] == after['regs'][r] for r in (*range(1, 18), 28, 29))
            assert after['sp'] == before['sp']+2
            stop('mux_prepare_done')
            guarded()
            return after['regs'][24], after['cycle']-before['cycle']
        stop('mux_prepare_ready')
        write_memory(emu, 'SPIRAM', 0, bytes((i*53+19) & 255 for i in range(0x20000)))
        for address, data in guards:
            write_memory(emu, 'SRAM', address, data)
        for name, old, new in pairs:
            write_memory(emu, 'SPIRAM', 0x15000, new['video'])
            write_memory(emu, 'SPIRAM', nt_base, old['video'][:2048])
            write_memory(emu, 'SPIRAM', oam_base, old['cpu'][0x200:0x300])
            write_memory(emu, 'SRAM', a('spy_sparse_oam'), new['cpu'][0x200:0x300])
            descriptor = nt_base.to_bytes(3, 'little')+oam_base.to_bytes(3, 'little')+old['cpu'][:2]
            write_memory(emu, 'SRAM', a('spy_sparse_previous'), descriptor)
            images, clocks = [], []
            before_spi = bytearray(emu.memory('SPIRAM', 0, 0x20000))
            for kind in (0, 1):
                write_memory(emu, 'SPIRAM', map_base, bytes([0xa7])*960)
                status, cycles = invoke(kind, new)
                assert status == 0, (name, kind, status)
                actual = emu.memory('SPIRAM', map_base, 960)
                before_spi[map_base:map_base+960] = actual
                assert emu.memory('SPIRAM', 0, 0x20000) == before_spi, (name, kind, 'SPI outside map')
                assert emu.memory('SRAM', a('spy_sparse_oam'), 256) == new['cpu'][0x200:0x300]
                assert emu.memory('SRAM', a('spy_sparse_previous'), 8) == descriptor
                images.append(actual)
                clocks.append(cycles)
            assert images[0] == images[1], (name, 'field masks differ from native row masks')
            required_cells = 0
            for y in range(240):
                old_flags, old_pal, _, _ = reference_line(tiles, old['cpu'], picture(old), y)
                new_flags, new_pal, _, _ = reference_line(tiles, new['cpu'], picture(new), y)
                needed = sum(1 << c for c in range(32) if old_flags[c*8:c*8+8] != new_flags[c*8:c*8+8] or old_pal[c//2] != new_pal[c//2])
                actual = int.from_bytes(images[0][y*4:y*4+4], 'little')
                assert needed & ~actual == 0, (name, y, 'missed source change')
                required_cells += needed.bit_count()
            if name in ('captured-after-a--captured-after-a', 'original-chr-oam-challenge--original-chr-oam-challenge',
                        'irrelevant-control-bits', 'lut-only-grayscale-emphasis', 'palette-only'):
                assert images[0] == bytes(960), (name, 'unchanged field should have no dirty cells')
            archive = directory/'fields'/(name+'.mask')
            write_if_changed(archive, images[0])
            results.append(dict(name=name, rows=240, cells_checked=7680, required_cells=required_cells,
                                marked_cells=sum(b.bit_count() for b in images[0]), field_cycles=clocks[0],
                                row_batch_cycles=clocks[1], archive=str(archive.relative_to(ROOT)), archive_sha256=h(archive)))
            print(f'PASS: native field dirty masks {name}: {clocks[0]} vs {clocks[1]} clocks', flush=True)
        # Valid maps crossing the 64-KiB boundary and ending exactly at 128 KiB.
        # Source inputs remain stable and disjoint from these alternate outputs.
        for target in (0xfff1, 0x1fc40):
            before_spi = bytearray(emu.memory('SPIRAM', 0, 0x20000))
            status, cycles = invoke(0, new, target)
            assert status == 0
            before_spi[target:target+960] = images[0]
            assert emu.memory('SPIRAM', 0, 0x20000) == before_spi
            results[-1].setdefault('alternate_outputs', []).append(dict(address=target, cycles=cycles))
        for target in (0x1fc41, 0x1ffff, 0x20000, 0xffff00, 0xffffff):
            before_spi = emu.memory('SPIRAM', 0, 0x20000)
            status, cycles = invoke(0, new, target)
            assert status == 2 and emu.memory('SRAM', 0x400, 112) == bytes([0xc7])*112
            assert emu.memory('SPIRAM', 0, 0x20000) == before_spi
            rejections.append(dict(address=target, status=status, cycles=cycles))
    assert hashes == {p: h(ROOT/p) for p in hashes} and all(h(p) == v for p, v in bindings.items())
    report = dict(passed=True, scope=__doc__, sources=hashes, bindings={str(p): v for p, v in bindings.items()},
                  rom_sha256=rom_hash, fixture_elf_sha256=h(elf), fixture_uze_sha256=h(elf.with_suffix('.uze')),
                  cases=len(results), native_calls=len(results)*2+2, rows_checked=len(results)*240,
                  cells_checked=len(results)*7680, invalid_calls=len(rejections), rejections=rejections,
                  workspace_bytes=112, output_bytes=960, results=results, host_dirty_masks_supplied=False,
                  native_field_invalidation_implemented=True, incremental_field_publication_implemented=False,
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
