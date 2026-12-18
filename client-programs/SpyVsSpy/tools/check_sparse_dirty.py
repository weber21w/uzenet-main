#!/usr/bin/env python3
"""Verify AVR-derived dirty masks followed by native retained-row composition.

The host supplies old/new source presentation and a retained old raw row, never
a dirty mask. Native comparison, row reload and selective composition must give
the independent new source image. History addresses are fixture allocations;
incremental field allocation/publication and game scheduling remain unfinished.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from check_fat import build, write_memory
from check_sparse import reference_line, packed
from mainloop_oracle import WorkEmulator
from mux_native_inputs import corpus
from rom import ROOT, Rom, source_rom, chr_pixels, write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def cases(frames):
    by_name = {r['name']: r for r in frames}
    names = [('captured-after-a', n) for n in ('captured-after-a', 'captured-right-120', 'captured-down-120', 'captured-left-120')]
    names += [(n, 'captured-after-a') for n in ('captured-right-120', 'captured-down-120', 'captured-left-120')]
    names += [('captured-title', 'captured-after-start'), ('captured-after-start', 'captured-after-second-start'),
              ('synthetic-80-1e', 'synthetic-91-1e'), ('synthetic-a0-1e', 'synthetic-b9-1e'),
              ('admission-1e', 'admission-18'), ('admission-10', 'admission-00'),
              ('maximum-line-capacity', 'admission-1e'), ('original-chr-oam-challenge', 'original-chr-oam-challenge')]
    result = [(a+'--'+b, by_name[a], by_name[b]) for a, b in names]
    base = by_name['synthetic-80-1e']
    cpu = bytearray(base['cpu'])
    cpu[0x200:0x300] = bytes([255, 0, 0, 0])*64
    for i in range(9):
        cpu[0x200+i*4:0x204+i*4] = bytes([31, (3+i)%256, i%4, 8+i*27])
    old = dict(base, cpu=bytes(cpu))
    def change(label, address, value):
        new = bytearray(cpu)
        new[address] = value
        result.append((label, old, dict(old, cpu=bytes(new))))
    change('early-y-exposes-remote-ninth', 0x200, 32)
    change('early-y-hides-and-admits-ninth', 0x200, 255)
    change('sprite-x-255-clips-without-wrap', 0x203, 255)
    change('sprite-tile', 0x201, 77)
    change('sprite-flips-priority-palette', 0x202, 0xe3)
    change('irrelevant-control-bits', 0, cpu[0] ^ 0xc6)
    change('lut-only-grayscale-emphasis', 1, cpu[1] ^ 0xe1)
    change('sprite-pattern-bank', 0, cpu[0] ^ 8)
    change('sprite-height', 0, cpu[0] ^ 32)
    change('background-pattern-bank', 0, cpu[0] ^ 16)
    change('physical-nametable', 0, cpu[0] ^ 1)
    change('background-left-clip', 1, cpu[1] ^ 2)
    change('sprite-left-clip', 1, cpu[1] ^ 4)
    for label, offset, value in (('tile-corner', 0, 42), ('tile-last-visible', 959, 77),
                                 ('attribute-pair-quadrants', 960, 0xe4), ('last-attribute', 1023, 0xff),
                                 ('palette-only', 2049, 0x23)):
        video = bytearray(old['video'])
        video[offset] = value
        result.append((label, old, dict(old, video=bytes(video))))
    return result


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
    sources = ('src/sparse_dirty_row.S', 'src/sparse_patch_row.S', 'src/sparse_oam_cell.S',
               'src/sparse_row_admit.S', 'src/sparse_oam_line.S', 'src/sparse_encode.S',
               'tests/sparse_dirty_fixture.S', str(kernel))
    elf, syms = build(args, 'sparse-dirty', sources, ('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    paths = (*sources, 'src/sparse_dirty.h', 'src/sparse_admit.h', 'src/sparse_line.S',
             'src/sparse_config.h', 'src/resident_state.h', 'src/ppu_config.h', 'src/storage_config.h',
             'tests/sparse_cell_fixture.S', 'tests/mux_foreground_fixture.S', 'tools/check_sparse_dirty.py',
             'tools/mux_native_inputs.py', 'tools/check_sparse.py', 'tools/check_fat.py', 'tools/mainloop_oracle.py',
             'tools/emulator.py', 'tools/sparse_format.py', 'tools/rom.py', 'data/storage.inc',
             'data/stream/config.inc', 'data/sparse/pair-encode.bin', 'data/SpyVsSpy.dat')
    hashes = {p: h(ROOT/p) for p in paths}
    directory = elf.parent
    run = directory/'run'
    run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():
        (run/'coderom.bin').symlink_to('/dev/null')
    a = lambda n: syms[n] & 65535
    # Unaligned input bases exercise carry across both 256-byte and 64-KiB
    # address boundaries without allocating any new production SPI region.
    nt_base, oam_base, row_base = 0xffc3, 0x12ff1, 0x140fd
    guard = bytes((i*53+19) & 255 for i in range(0x1000-0x400-278))
    ys = (0, 7, 8, 15, 16, 31, 32, 33, 39, 47, 63, 64, 95, 127, 128, 223, 239)
    results, rejected = [], []
    with WorkEmulator(args.emulator, elf.with_suffix('.uze'), run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}')
            emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        stop('mux_prepare_ready')
        write_memory(emu, 'SPIRAM', 0, (ROOT/'data/SpyVsSpy.dat').read_bytes())
        write_memory(emu, 'SRAM', 0x400+278, guard)
        for name, old, new in pairs:
            write_memory(emu, 'SPIRAM', 0x15000, new['video'])
            write_memory(emu, 'SPIRAM', nt_base, old['video'][:2048])
            write_memory(emu, 'SPIRAM', oam_base, old['cpu'][0x200:0x300])
            write_memory(emu, 'SRAM', a('spy_sparse_oam'), new['cpu'][0x200:0x300])
            descriptor = nt_base.to_bytes(3, 'little')+oam_base.to_bytes(3, 'little')+old['cpu'][:2]
            write_memory(emu, 'SRAM', a('spy_sparse_previous'), descriptor)
            write_memory(emu, 'SRAM', a('spy_dirty_retained_pointer'), row_base.to_bytes(3, 'little'))
            external = bytearray(emu.memory('SPIRAM', 0, 0x20000))
            for y in ys:
                old_flags, old_pal, old_admit, _ = reference_line(tiles, old['cpu'], picture(old), y)
                new_flags, new_pal, new_admit, _ = reference_line(tiles, new['cpu'], picture(new), y)
                needed = sum(1 << c for c in range(32) if old_flags[c*8:c*8+8] != new_flags[c*8:c*8+8] or old_pal[c//2] != new_pal[c//2])
                initial = old_flags+old_pal+bytes([0x67])*4+bytes([248, old_admit])
                write_memory(emu, 'SPIRAM', row_base, initial)
                external[row_base:row_base+278] = initial
                masks, cycles, comparison_cycles = [], [], []
                for method, target in ((4, 'spy_dirty_then_patch'), (5, 'spy_dirty_then_encode')):
                    stop('mux_prepare_run')
                    write_memory(emu, 'SRAM', a('mux_prepare_kind'), bytes([1, *new['cpu'][:2], y]))
                    write_memory(emu, 'SRAM', a('cell_column'), bytes([0, method]))
                    write_memory(emu, 'SRAM', a('spy_sparse_dirty_mask'), bytes([0xa5])*4)
                    write_memory(emu, 'SRAM', 0x400, bytes([0xc7])*278)
                    stop(target)
                    emu.commands(f'WRITE_REG R{r} {(r*37+y*13+method*19)&255}' for r in (*range(2, 18), 28, 29))
                    before = emu.command('READ_REGS')
                    return_pc = int.from_bytes(emu.memory('SRAM', (before['sp']+1) & 4095, 2), 'big')
                    stop('spy_sparse_dirty_row')
                    comparison_before = emu.command('READ_REGS')
                    comparison_return = int.from_bytes(emu.memory('SRAM', (comparison_before['sp']+1) & 4095, 2), 'big')
                    emu.command(f'RUN_TO {comparison_return}')
                    emu.wait()
                    comparison_after = emu.command('READ_REGS')
                    assert comparison_after['regs'][24] == 0
                    assert all(comparison_before['regs'][r] == comparison_after['regs'][r] for r in (*range(1, 18), 28, 29))
                    comparison_cycles.append(comparison_after['cycle']-comparison_before['cycle'])
                    emu.command(f'RUN_TO {return_pc}')
                    emu.wait()
                    after = emu.command('READ_REGS')
                    assert after['regs'][24] == 0, (name, y, method, 'status')
                    assert all(before['regs'][r] == after['regs'][r] for r in (*range(1, 18), 28, 29))
                    assert after['sp'] == before['sp']+2
                    mask = int.from_bytes(emu.memory('SRAM', a('spy_sparse_dirty_mask'), 4), 'little')
                    assert needed & ~mask == 0, (name, y, hex(needed), hex(mask), 'missed change')
                    if name in ('captured-after-a--captured-after-a', 'original-chr-oam-challenge--original-chr-oam-challenge',
                                'irrelevant-control-bits', 'lut-only-grayscale-emphasis', 'palette-only'):
                        assert mask == 0, (name, y, 'unnecessary full update')
                    if name == 'early-y-exposes-remote-ninth' and y == 32:
                        assert mask == 0xffffffff, 'admission can expose a remote ninth sprite'
                    actual = emu.memory('SRAM', 0x400, 278)
                    if method == 4:
                        assert after['regs'][22] == mask.bit_count()
                        assert actual[:272] == new_flags+new_pal, (name, y, 'native dirty patch output')
                        if not mask:
                            assert actual == initial
                    else:
                        packet = packed(new_flags)
                        assert after['regs'][22] == len(packet) and actual[:len(packet)] == packet
                        assert actual[256:272] == new_pal
                    if mask:
                        assert actual[277] == new_admit
                    assert emu.memory('SRAM', 0x400+278, len(guard)) == guard
                    assert emu.memory('SRAM', a('spy_sparse_previous'), 8) == descriptor
                    assert emu.memory('SRAM', a('spy_sparse_oam'), 256) == new['cpu'][0x200:0x300]
                    masks.append(mask)
                    cycles.append(after['cycle']-before['cycle'])
                    stop('mux_prepare_done')
                assert masks[0] == masks[1]
                assert comparison_cycles[0] == comparison_cycles[1]
                results.append(dict(name=name, y=y, required_mask=needed, native_mask=masks[0],
                                    updated_cells=masks[0].bit_count(), raw_cycles=cycles[0], encoded_cycles=cycles[1],
                                    comparison_cycles=comparison_cycles[0],
                                    packet_sha256=sha256(packed(new_flags)).hexdigest()))
            # Whole SPI preservation checks include unaligned old inputs,
            # payload, current NT and every retained input row.
            assert emu.memory('SPIRAM', nt_base, 2048) == old['video'][:2048]
            assert emu.memory('SPIRAM', oam_base, 256) == old['cpu'][0x200:0x300]
            assert emu.memory('SPIRAM', 0x15000, len(new['video'])) == new['video']
            assert emu.memory('SPIRAM', row_base, 278) == initial
            assert emu.memory('SPIRAM', 0, 0x20000) == external
            print(f'PASS: AVR-derived dirty cells {name}', flush=True)
        # All invalid Y values must reject before scratch/mask writes, both
        # directly and through the composed row operation.
        for y in range(240, 256):
            for target in ('spy_sparse_dirty_row', 'spy_dirty_then_patch'):
                stop('mux_prepare_run')
                write_memory(emu, 'SRAM', a('mux_prepare_kind'), bytes([1, 0x80, 0x1e, y]))
                write_memory(emu, 'SRAM', a('cell_column'), bytes([0, 4]))
                seed, bits = bytes([0xe7])*278, bytes.fromhex('12345678')
                write_memory(emu, 'SRAM', 0x400, seed)
                write_memory(emu, 'SRAM', a('spy_sparse_dirty_mask'), bits)
                stop(target)
                before = emu.command('READ_REGS')
                return_pc = int.from_bytes(emu.memory('SRAM', (before['sp']+1) & 4095, 2), 'big')
                emu.command(f'RUN_TO {return_pc}')
                emu.wait()
                after = emu.command('READ_REGS')
                assert after['regs'][24] == 2 and after['sp'] == before['sp']+2
                assert all(before['regs'][r] == after['regs'][r] for r in (*range(1, 18), 28, 29))
                assert emu.memory('SRAM', 0x400, 278) == seed
                assert emu.memory('SRAM', a('spy_sparse_dirty_mask'), 4) == bits
                rejected.append(dict(y=y, entry=target, status=2))
                stop('mux_prepare_done')
    assert hashes == {p: h(ROOT/p) for p in hashes} and all(h(p) == v for p, v in bindings.items())
    report = dict(passed=True, scope=__doc__, sources=hashes, bindings={str(p): v for p, v in bindings.items()},
                  rom_sha256=rom_hash, fixture_elf_sha256=h(elf), fixture_uze_sha256=h(elf.with_suffix('.uze')),
                  pairs=len(pairs), cases=len(results), native_calls=len(results)*2,
                  updated_cells_checked=sum(r['updated_cells'] for r in results), invalid_calls=len(rejected),
                  rejections=rejected, results=results, host_dirty_masks_supplied=False,
                  native_dirty_tracking_implemented=True, native_retained_row_patch_implemented=True,
                  incremental_field_publication_implemented=False, production_deadline_qualified=False,
                  full_game_fit_qualified=False, gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'), json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel', 'packrom', 'emulator'):
        p.add_argument('--'+name, required=True)
    p.add_argument('--avr-prefix', default='avr-')
    p.add_argument('--reference', default=str(ROOT/'data/reference'))
    p.add_argument('--limit', type=int)
    main(p.parse_args())
