#!/usr/bin/env python3
"""Execute RGB AVR primitives against original CHR; no full-frame timing claim."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess

from check_fat import build, write_memory
from emulator import Emulator
from generate_ram13 import generate
from rom import ROOT, Rom, chr_pixels, source_rom, write_if_changed
from tile_encoding import pair_tables


def records(rom):
    # Every original tile/row, both flip directions and both priorities.
    for tile in range(512):
        for row in range(8):
            p0, p1 = rom.chr[tile * 16 + row], rom.chr[tile * 16 + row + 8]
            for flags in range(4):
                n = (tile + row) % 8 + 1
                mask = (0xff, 0x7f, 0xfe, 0x55, 0xaa, 0x81, 0, 0x18)[row]
                yield bytes((p0, p1, mask, (tile * 37 + row) & 255,
                             flags, n, row, 8 - n, 0, 255, 0x55, 0,
                             0, 31, 63, 95, 127, 159, 191, 255))
    # Independently exhaust original BG opacity, including opaque RGB black.
    for opacity in range(256):
        for n in range(1, 9):
            for flags in (0, 2):
                yield bytes((0x6d, 0xb6, 255, opacity, flags, n,
                             opacity % 8, 8 - n, 0, 0x55, 255, 0,
                             0, 31, 63, 95, 127, 159, 191, 255))


def expected_row(record, initial):
    p0, p1, mask, bg, flags, n, row, x, *palette = record[:12]
    result = bytearray(initial)
    for i in range(8):
        source = i if flags & 1 else 7 - i
        color = ((p0 >> source) & 1) | (((p1 >> source) & 1) << 1)
        if not color or not mask & (128 >> i):
            continue
        dest = row * 8 + x + i if i < n else 64 + row * 8 + i - n
        result[dest] = record[12+i] if flags & 2 and bg & (128 >> i) else palette[color - 1]
    return bytes(result)


def main(a):
    generate()
    rom_path = source_rom()
    rom = Rom.read(rom_path)
    assert (ROOT/'data/source/chr.bin').read_bytes() == rom.chr
    # Reconstruct each catalog entry from its recorded original CHR/palette
    # key. A stale generated atlas cannot silently become the BG test oracle.
    catalog = json.loads((ROOT/'data/mode13/manifest.json').read_text())
    assert catalog['rom_sha256'] == rom.digest
    atlas = (ROOT/'data/mode13/rom-tiles.bin').read_bytes()
    encode, _ = pair_tables()
    tiles = chr_pixels(rom.chr)
    identities = ((0,1,2,3), (0,4,2,3), (0,5,2,6), (0,7,2,8))
    for i, entry in enumerate(catalog['keys']):
        pixels = [identities[entry['palette']][c] for c in tiles[entry['chr_tile']]]
        assert atlas[i*32:(i+1)*32] == bytes(encode[a | b << 4] for a,b in zip(pixels[::2],pixels[1::2]))
    assert len(catalog['keys']) == 191 and atlas[-32:] == bytes((254,))*32
    reverse = bytes(int(f'{i:08b}'[::-1], 2) for i in range(256))
    write_if_changed(ROOT / 'data/rgb/bitreverse.bin', reverse)
    inputs = ('src/rgb_blit.S', 'tests/rgb_blit_fixture.S',
              'tools/check_rgb_blit.py', 'data/source/chr.bin',
              'data/rgb/bitreverse.bin', 'data/mode13/rom-tiles.bin',
              'tools/rgb_scene_probe.py', 'tools/check_sparse.py', 'tools/nes_colors.py',
              'tools/title_assets.py', 'tools/emulator.py', 'tools/check_fat.py',
              'data/mode13/manifest.json', 'tools/tile_encoding.py')
    hashes = {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in inputs}
    elf, sy = build(a, 'rgb-blit', inputs[:2], ('-Wl,-Tdata=0x800e00',))
    assert (sy['rgb_records'] & 65535) == 0xe00
    assert (sy['_end'] & 65535) < 0x1000
    addr = lambda name: sy[name] & 65535
    cases = list(records(rom))
    if a.limit:
        cases = cases[:a.limit]
    timings, expansions, scene_results, scene_bindings = [], [], [], {}
    guard_start = sy['_end'] & 65535
    guard = bytes((i * 17 + 9) & 255 for i in range(0x10e0-guard_start))
    with Emulator(a.emulator, elf.with_suffix('.uze'), elf.parent / 'emulator') as emu:
        def internal(address, size, value=None):
            result = bytearray()
            while size:
                count = min(size, 4096 - (address & 4095))
                if value is None:
                    result.extend(emu.memory('SRAM', address & 4095, count))
                else:
                    write_memory(emu, 'SRAM', address & 4095, value[:count])
                    value = value[count:]
                address += count
                size -= count
            return bytes(result)

        def stop(name):
            emu.command(f'RUN_TO {sy[name] // 2}')
            emu.wait()
            state = emu.command('READ_REGS')
            assert state['pc'] & 0x7fff == sy[name] // 2, (name, state)
            return state

        stop('rgb_ready')
        internal(guard_start, len(guard), guard)
        palette_guard = bytes((i*29+17) & 255 for i in range(256))
        write_memory(emu, 'SRAM', 0xd00, palette_guard)
        for start in range(0, len(cases), 24):
            batch = cases[start:start + 24]
            initial = bytes((i * 37 + start * 11) & 255 for i in range(3072))
            expected = bytearray(initial)
            for i, record in enumerate(batch):
                expected[i * 128:(i + 1) * 128] = expected_row(record, initial[i * 128:(i + 1) * 128])
            write_memory(emu, 'SRAM', 0x100, initial)
            write_memory(emu, 'SRAM', addr('rgb_records'), b''.join(batch))
            write_memory(emu, 'SRAM', addr('rgb_count'), bytes((len(batch), 0)))
            stop('rgb_done')
            actual = emu.memory('SRAM', 0x100, 3072)
            assert actual == expected, ('RGB pixels/ownership', start,
                [(i, x, y) for i, (x, y) in enumerate(zip(actual, expected)) if x != y][:8])
            assert internal(guard_start, len(guard)) == guard, 'stack/scratch ownership'
            assert emu.memory('SRAM', 0xd00, 256) == palette_guard, 'palette ownership'
            assert emu.memory('SRAM', addr('rgb_records'), len(batch)*20) == b''.join(batch), 'input ownership'
            stop('rgb_ready')
            if start % 2400 == 0:
                print(f'PASS RGB rows {start + len(batch)}/{len(cases)}', flush=True)

        # Deliberate path samples include all three solid colours, clipping,
        # transparent rows, all split points, priority, and flips. Whole-suite
        # pixel checks above are separate from these isolated timing samples.
        samples = []
        for n in range(1, 9):
            for p0, p1 in ((255, 0), (0, 255), (255, 255), (0x6d, 0xb6), (0, 0)):
                for flags in (0, 1, 2, 3):
                    for opacity in ((0, 0x55, 255) if flags & 2 else (0,)):
                        samples.append(bytes((p0, p1, 255, opacity, flags, n, 7, 8-n, 0, 255, 0x55, 0,
                                              0, 31, 63, 95, 127, 159, 191, 255)))
        for record in samples:
            write_memory(emu, 'SRAM', addr('rgb_records'), record)
            write_memory(emu, 'SRAM', addr('rgb_count'), b'\1\0')
            before_fetch = stop('rgb_ready')
            entry = 'spy_rgb_blit_behind_row' if record[4] & 2 else 'spy_rgb_blit_row'
            before = stop(entry)
            before_pixels = emu.memory('SRAM', 0x100, 128)
            after = stop('rgb_row_done')
            assert emu.memory('SRAM', 0x100, 128) == expected_row(record, before_pixels), 'timed row pixels'
            preserve = (*range(2, 18), 28, 29)
            assert all(before['regs'][i] == after['regs'][i] for i in preserve), 'row ABI'
            assert after['regs'][1] == 0
            # Front call returns through a fixture RJMP; behind falls through.
            clocks = after['cycle'] - before['cycle'] + 4 - (0 if record[4] & 2 else 2)
            timings.append(dict(planes=list(record[:2]), flags=record[4], left_pixels=record[5],
                                call_clocks=clocks,
                                fixture_setup_and_call_clocks=after['cycle']-before_fetch['cycle']))
            stop('rgb_done')
            stop('rgb_ready')
        palette = bytes((i * 29 + 17) & 255 for i in range(256))
        write_memory(emu, 'SRAM', 0xd00, palette)
        for tile in range(len(atlas) // 32):
            write_memory(emu, 'SRAM', addr('rgb_operation'), b'\1' + tile.to_bytes(2, 'little'))
            before = stop('spy_rgb_expand_tile')
            before_next_tile = emu.memory('SRAM', 0x140, 64)
            after = stop('rgb_expand_done')
            actual = emu.memory('SRAM', 0x100, 64)
            expected = bytes(palette[c + side] for c in atlas[tile*32:(tile+1)*32] for side in (0, 1))
            assert actual == expected, ('background expansion', tile)
            assert emu.memory('SRAM', 0x140, 64) == before_next_tile, 'background tile ownership'
            assert emu.memory('SRAM', 0xd00, 256) == palette, 'background palette ownership'
            assert all(before['regs'][i] == after['regs'][i] for i in (*range(2, 18), 28, 29)), 'expand ABI'
            assert after['regs'][1] == 0
            expansions.append(after['cycle'] - before['cycle'] + 4)
            stop('rgb_done')
            stop('rgb_ready')
        if not a.limit:
            from rgb_scene_probe import prepare, replay
            probes, scene_bindings = prepare(rom, a.reference)
            scene_results = replay(emu, sy, stop, probes, max(expansions))
    assert hashes == {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in inputs}
    assert Rom.read(rom_path).digest == rom.digest
    report = dict(passed=True, scope=__doc__, sources=hashes, rom_sha256=rom.digest,
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),
        emulator_sha256=sha256(Path(a.emulator).read_bytes()).hexdigest(),
        row_cases=len(cases), row_timing_samples=timings,
        maximum_sampled_row_call_clocks=max(t['call_clocks'] for t in timings),
        background_tiles=len(expansions), background_copy_call_clocks=sorted(set(expansions)),
        fixture_tile_slots=48, fixture_tiles_are_not_a_runtime_limit=True,
        sprite_input_bytes_per_tile=16, rgb_output_bytes_per_tile=64,
        host_supplies_geometry_and_original_bg_opacity=True,
        physical_raster_qualified=False, full_frame_qualified=False,
        production_runtime_changed=False)
    report['scenes'] = scene_results
    report['scene_input_sha256'] = scene_bindings
    write_if_changed(elf.parent / 'report.json', json.dumps(report, indent=2) + '\n')
    print(f"PASS: {len(cases)} rows; sampled row max {report['maximum_sampled_row_call_clocks']} clocks; "
          f"{len(expansions)} BG tiles at {sorted(set(expansions))} clocks", flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator', required=True)
    parser.add_argument('--packrom', required=True)
    parser.add_argument('--avr-prefix', default='avr-')
    parser.add_argument('--limit', type=int, default=0)
    parser.add_argument('--reference', default=str(ROOT/'data/reference'))
    main(parser.parse_args())
