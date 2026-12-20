#!/usr/bin/env python3
"""Verify native source -> retained image -> complete mixed-raster plans.

Only original ROM/CPU/PPU inputs are supplied. Native code builds/updates the
retained image, compacts its foreground rows and publishes complete shared or
streaming MUXR plans. Chained room updates retain native image/history state.
This still rebuilds a whole plan; no gameplay rendering deadline is claimed.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from audit_mux_plan import package
from check_fat import build, write_memory
from mainloop_oracle import WorkEmulator
from mux_foreground_format import BASE, CAPACITY
from mux_native_inputs import corpus
from mux_shared_format import plan
from rom import ROOT, write_if_changed

P_BASE, P_BYTES, S_BASE, S_END, RETAIN, RETAIN_END = 0x18000, 23775, 0x1dd00, 0x1e623, 0x20000, 0x28120


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    frames, bindings, rom_hash = corpus(args.reference)
    if args.limit:
        frames = frames[:args.limit]
    all_frames, _, _ = corpus(args.reference)
    by_name = {r['name']: r for r in all_frames}
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/mux_retained_field.S', 'src/sparse_retained_packet.S', 'src/mux_dictionary.S',
               'src/mux_stream_init.S', 'src/mux_stream_row.S', 'src/mux_interleave.S',
               'src/sparse_retained.S', 'src/sparse_decode.S', 'src/sparse_dirty_field.S',
               'src/sparse_patch_row.S', 'src/sparse_oam_cell.S', 'src/sparse_row_admit.S',
               'src/sparse_oam_line.S', 'src/sparse_encode.S', 'src/direct_split.S',
               'tests/mux_retained_plan_fixture.S', str(kernel))
    elf, syms = build(args, 'mux-retained-plan', sources, ('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    directory = elf.parent
    info = directory/'fixture.properties'
    write_if_changed(info, 'name=Spy retained MUX plan test\nauthor=Uzebox port project\nyear=2026\nspiram=4\n'
                     +'dependency='+str(ROOT/'data/SpyVsSpy.dat')+'\n')
    subprocess.run([str(Path(args.packrom).resolve()), str(elf.with_suffix('.hex')), str(elf.with_suffix('.uze')), str(info)],
                   cwd=ROOT/'default', check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    paths = (*sources, 'src/mux_foreground.S', 'src/mux_native_field.S', 'src/mux_complete_field.S',
             'src/mux_foreground.h', 'src/mux_plan.h', 'src/mux_stream_plan.h', 'src/sparse_retained.h',
             'src/sparse_dirty_field.h', 'src/sparse_dirty.h', 'src/sparse_admit.h', 'src/sparse_config.h',
             'src/sparse_line.S', 'src/resident_state.h', 'src/ppu_config.h', 'src/storage_config.h',
             'tests/mux_foreground_fixture.S', 'tools/check_mux_retained_plan.py', 'tools/check_fat.py',
             'tools/mainloop_oracle.py', 'tools/emulator.py', 'tools/rom.py', 'tools/mux_native_inputs.py',
             'tools/mux_shared_format.py', 'tools/mux_format.py', 'tools/audit_mux_plan.py',
             'tools/direct_frame_format.py', 'tools/sparse_format.py', 'tools/check_sparse.py',
             'data/SpyVsSpy.dat', 'data/storage.inc', 'data/stream/config.inc',
             'data/sparse/pair-encode.bin', 'data/sparse/pair-vertices.bin')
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
    results, errors = [], []
    with WorkEmulator(args.emulator, elf.with_suffix('.uze'), run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}')
            emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        def source(frame):
            write_memory(emu, 'SPIRAM', 0x10000, frame['cpu'])
            write_memory(emu, 'SPIRAM', 0x15000, frame['video'])
            write_memory(emu, 'SRAM', a('spy_sparse_oam'), frame['cpu'][0x200:0x300])
        def invoke(kind, frame, method=0, chosen=None, gold=None):
            stop('mux_prepare_run')
            write_memory(emu, 'SRAM', a('mux_prepare_kind'), bytes([kind, *frame['cpu'][:2], 0]))
            write_memory(emu, 'SRAM', a('mux_retained_method'), bytes([method]))
            target = 'spy_mux_retained_field' if method else ('spy_sparse_retained_init' if kind == 0 else 'spy_sparse_retained_update')
            stop(target)
            emu.commands(f'WRITE_REG R{r} {(r*37+kind*13+method*17)&255}' for r in (*range(2, 18), 28, 29))
            before = emu.command('READ_REGS')
            return_pc = int.from_bytes(emu.memory('SRAM', (before['sp']+1) & 4095, 2), 'big')
            if chosen is not None:
                stop('spy_mux_retained_shared_publish' if chosen['immutable_foreground_cache'] else 'spy_mux_retained_field_publish')
                pending = emu.memory('SPIRAM', P_BASE, P_BYTES)
                assert pending[:4] == bytes(4) and pending[4:] == gold[4:], (frame['name'], 'premature plan publication')
            emu.command(f'RUN_TO {return_pc}')
            emu.wait()
            after = emu.command('READ_REGS')
            assert all(before['regs'][r] == after['regs'][r] for r in (*range(1, 18), 28, 29))
            assert after['sp'] == before['sp']+2
            stop('mux_prepare_done')
            for address, data in guards:
                assert emu.memory('SRAM', address, len(data)) == data, ('SRAM guard', hex(address))
            return after['regs'][24], after['regs'][22] | after['regs'][23] << 8, after['cycle']-before['cycle']
        def prepare(frame, chained=False):
            source(frame)
            status, extent, image_cycles = invoke(1 if chained else 0, frame)
            assert status == 0 and extent <= 240
            retained = emu.memory('SPIRAM', RETAIN, RETAIN_END-RETAIN)
            chosen = plan(frame['field'])
            assert chosen['admitted']
            gold = bytearray(package(frame['field'], chosen))
            gold[4], gold[54] = 2, int(chosen['refill_bytes'] != 0)
            write_memory(emu, 'SPIRAM', BASE, bytes([0x97])*CAPACITY)
            write_memory(emu, 'SPIRAM', P_BASE, bytes([0xb7])*P_BYTES)
            write_memory(emu, 'SPIRAM', S_BASE, bytes([0xd7])*(S_END-S_BASE))
            before_spi = bytearray(emu.memory('SPIRAM', 0, 0x40000))
            status, size, plan_cycles = invoke(1, frame, 1, chosen, gold)
            assert status == 0 and size == P_BYTES, (frame['name'], 'retained plan', status, size)
            actual = emu.memory('SPIRAM', P_BASE, P_BYTES)
            assert actual == gold
            snapshot = (ROOT/frame['snapshot']).read_bytes()
            assert emu.memory('SPIRAM', BASE, len(snapshot)) == snapshot, (frame['name'], 'retained FG compaction')
            assert emu.memory('SPIRAM', RETAIN, RETAIN_END-RETAIN) == retained
            assert emu.memory('SRAM', a('spy_sparse_oam'), 256) == frame['cpu'][0x200:0x300]
            external = emu.memory('SPIRAM', 0, 0x40000)
            for start, end in ((BASE, BASE+len(snapshot)), (P_BASE, P_BASE+P_BYTES), (S_BASE, S_END)):
                before_spi[start:end] = external[start:end]
            assert external == before_spi, (frame['name'], 'SPI outside native plan arenas')
            archive = directory/'plans'/((('chain-' if chained else '')+frame['name'])+'.mux')
            write_if_changed(archive, actual)
            results.append(dict(name=frame['name'], chained=chained, source=frame['source'], source_sha256=frame['source_sha256'],
                                snapshot=frame['snapshot'], snapshot_sha256=frame['snapshot_sha256'],
                                plan_file=str(archive.relative_to(ROOT)), plan_sha256=h(archive),
                                retained_sha256=sha256(retained).hexdigest(), image_cycles=image_cycles,
                                updated_rows=extent, plan_cycles=plan_cycles, immutable_foreground_cache=chosen['immutable_foreground_cache']))
            print(f"PASS: retained {'update' if chained else 'init'} -> complete native plan {frame['name']}: {plan_cycles} clocks", flush=True)
        stop('mux_prepare_ready')
        write_memory(emu, 'SPIRAM', 0, bytes((i*53+19) & 255 for i in range(0x40000)))
        write_memory(emu, 'SPIRAM', 0, (ROOT/'data/SpyVsSpy.dat').read_bytes())
        for address, data in guards:
            write_memory(emu, 'SRAM', address, data)
        for frame in frames:
            prepare(frame)
        if not args.limit:
            prepare(by_name['captured-after-a'])
            for name in ('captured-right-120', 'captured-down-120', 'captured-left-120', 'captured-after-a', 'captured-after-a'):
                prepare(by_name[name], True)
            frame = by_name['captured-after-a']
        valid = emu.memory('SPIRAM', RETAIN, RETAIN_END-RETAIN)
        # Header and first-row metadata faults must leave both published magic
        # words invalid. Inputs are restored from actual native output.
        for offset, value in ((0, 0), (4, 2), (5, frame['cpu'][0] ^ 1), (8, 239), (10, 127),
                              (32+100, 4), (32+116, 9), (32+117, 67), (32+117, 69)):
            write_memory(emu, 'SPIRAM', RETAIN, valid)
            write_memory(emu, 'SPIRAM', RETAIN+offset, bytes([value]))
            status, _, cycles = invoke(1, frame, 1)
            assert status == 1 and emu.memory('SPIRAM', P_BASE, 1) == b'\0'
            assert emu.memory('SPIRAM', BASE, 1) == b'\0'
            errors.append(dict(offset=offset, value=value, status=status, cycles=cycles))
    assert hashes == {p: h(ROOT/p) for p in hashes} and all(h(p) == v for p, v in bindings.items())
    report = dict(passed=True, scope=__doc__, sources=hashes, bindings={str(p): v for p, v in bindings.items()},
                  rom_sha256=rom_hash, fixture_elf_sha256=h(elf), fixture_uze_sha256=h(elf.with_suffix('.uze')),
                  properties_sha256=h(info), cases=len(results), results=results, errors=errors,
                  chained_updates=sum(r['chained'] for r in results), host_packets_supplied=False,
                  host_plans_supplied=False, native_retained_plan_publication_implemented=True,
                  incremental_plan_allocation_implemented=False, production_deadline_qualified=False,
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
