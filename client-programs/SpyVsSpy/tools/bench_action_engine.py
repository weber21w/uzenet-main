#!/usr/bin/env python3
"""Measure verified native action paths with raster/full NMI/audio disabled.

Includes the test-only ordered-I/O adapter with supplied APUSTATUS values.
CLI timings exclude the source-work scheduler and are not worst-case bounds.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import sys
from check_fat import write_memory
from check_action_engine import FUNCTIONS, family
from action_vectors import cases
from action_oracle import reference
from emulator import Emulator
from rom import ROOT, Rom, source_rom, write_if_changed


def main(args):
    if args.py65_path: sys.path.insert(0, str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom = Rom.read(source_rom()); results = []; hashes = {}
    selected = {'timeline-0-25-0', 'timeline-32-27-10', 'timeline-0-16-0',
                'ram-record-copy-0-167', 'direct-command-3-0', 'direct-command-3-10',
                'sound-32-1-128-0'}
    vectors = cases(rom)
    rows = [v for v in vectors if v[0].startswith('entry-') or v[0] in selected]
    assert selected <= {v[0] for v in rows}
    base = vectors[0]
    for seed in (0, 10):
        before = bytearray(base[4]); before[0x37] = 16; before[0x57] = 20
        rows.append((f'pair-16-20-{seed}', 0, 0, 0, bytes(before), base[5], base[6], seed))
    pair_path = ROOT/'data/tests/action-engine-pairs/report.json'
    pairs = json.loads(pair_path.read_text()); assert pairs['passed']
    for p, h in pairs['sources'].items(): assert sha256((ROOT/p).read_bytes()).hexdigest() == h, p
    assert sha256((pair_path.parent/'action-engine-pairs.elf').read_bytes()).hexdigest() == pairs['fixture_elf_sha256']
    hashes['action-engine-pairs'] = sha256(pair_path.read_bytes()).hexdigest()
    for suite in ('engine', 'motion', 'io'):
        name = 'action-engine-' + suite; directory = ROOT / 'data/tests' / name
        report = json.loads((directory / 'report.json').read_text()); assert report['passed']
        for p, h in report['sources'].items(): assert sha256((ROOT / p).read_bytes()).hexdigest() == h, p
        hashes[name] = sha256((directory / 'report.json').read_bytes()).hexdigest()
        elf = directory / (name + '.elf')
        assert sha256(elf.read_bytes()).hexdigest() == report['fixture_elf_sha256']
        symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
            [args.avr_prefix + 'nm', '-n', str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
        inputs = [v for v in rows if family(v[1]) == suite]
        with Emulator(args.emulator, elf.with_suffix('.uze'), directory / 'benchmark') as emu:
            def stop(symbol): emu.command(f'RUN_TO {symbols[symbol]//2}'); emu.wait()
            stop('main'); emu.command('SD_RESET'); stop('call_ready')
            for index, (label, kind, actor, argument, before, video, pads, seed) in enumerate(inputs):
                cpus = []
                def measured(**kwargs):
                    cpu = MPU(**kwargs); cpus.append(cpu); return cpu
                spec = FUNCTIONS[kind]
                after, expected_video, waits, samples, value, delays, io = reference(
                    measured, rom, spec, actor, argument, before, video, pads, apu_seed=seed)
                if index: stop('call_run')
                write_memory(emu, 'SPIRAM', 0x10000, before)
                write_memory(emu, 'SPIRAM', 0x15000, video)
                write_memory(emu, 'SRAM', symbols['action_apu_seed'] & 4095, bytes([seed, 0]))
                io_guard = bytes((i*29+17) & 255 for i in range(256))
                write_memory(emu, 'SPIRAM', 0x1a400, io_guard)
                assert len(pads) == 3
                write_memory(emu, 'SRAM', symbols['call_stream_len'] & 4095, bytes(2))
                packet = struct.pack('<HBBBB', symbols[spec[1]]//2, actor, argument, 0, 0) + pads
                write_memory(emu, 'SRAM', symbols['call_target'] & 4095, packet)
                stop(spec[1]); begin = emu.command('READ_REGS')
                emu.command('STEP_OUT'); emu.wait(); end = emu.command('READ_REGS')
                stop('call_done')
                assert emu.memory('SRAM', symbols['call_status'] & 4095, 1) == b'\0', label
                actual = emu.memory('SPIRAM', 0x10000, 2048)
                assert actual[:0x160]+actual[0x200:] == after[:0x160]+after[0x200:], label
                assert emu.memory('SPIRAM', 0x15000, 2084) == expected_video, label
                count = emu.memory('SRAM', symbols['action_io_count'] & 4095, 1)[0]
                assert count == len(io), label
                trace = emu.memory('SPIRAM', 0x1a400, 256)
                expected_io = bytes(b for event in io for b in event)
                assert trace[:count*4] == expected_io and trace[count*4:] == io_guard[count*4:], label
                if value is not None:
                    assert emu.memory('SRAM', symbols['call_value'] & 4095, 1)[0] == value, label
                assert struct.unpack('<HH', emu.memory('SRAM', symbols['call_waits'] & 4095, 4)) == (waits, samples), label
                cycles = end['cycle'] - begin['cycle']
                results.append({'fixture': label, 'function': spec[1], 'native_avr_cycles': cycles,
                    'original_body_cycles': cpus[0].processorCycles,
                    'original_injected_video_cycles': sum(c.processorCycles for c in cpus[1:]),
                    'video_callbacks': waits, 'pad_samples': samples, 'source_io_events': len(io),
                    'apu_status_input': seed, 'fade_short': delays[0], 'fade_long': delays[1],
                    'fade_source_cycles': delays[2]})
                print(spec[1], label, cycles, 'AVR cycles', flush=True)
    write_if_changed(ROOT / 'data/tests/action-engine-benchmark.json', json.dumps({
        'passed': True, 'scope': __doc__, 'rom_sha256': rom.digest, 'oracle_report_sha256': hashes,
        'checker_sha256': sha256(Path(__file__).read_bytes()).hexdigest(), 'results': results}, indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator', required=True); p.add_argument('--py65-path')
    p.add_argument('--avr-prefix', default='avr-')
    main(p.parse_args())
