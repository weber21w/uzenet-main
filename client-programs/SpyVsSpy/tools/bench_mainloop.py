#!/usr/bin/env python3
"""Measure verified native main-loop work paths with raster/full NMI/audio disabled.

Includes test-only ordered I/O and per-instruction work counting/digest observers.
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
from check_mainloop import FUNCTIONS, family
from mainloop_vectors import cases
from mainloop_oracle import reference, WorkEmulator
from rom import ROOT, Rom, source_rom, write_if_changed


def main(args):
    if args.py65_path: sys.path.insert(0, str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom = Rom.read(source_rom()); results = []; hashes = {}
    selected = {f'{mode}-0-{kind}' for mode in range(3) for kind in ('begin','iteration','loop-return')}
    selected |= {f'clock-{v}' for v in (0,59,60,187,188,255)}
    selected |= {f'human-input-{v}' for v in (0,1,64,128)}
    selected |= {'motion-flags-255-255','expiry-last-0','expiry-last-32','winner-demo-0','winner-demo-32'}
    selected |= {f'demo-{kind}-{mode}' for mode in range(3) for kind in ('pause-quit','repeated-loop')}
    rows = [v for v in cases(rom) if v[0] in selected]
    assert selected == {v[0] for v in rows}
    for suite in ('begin', 'iteration', 'timeline', 'control'):
        name = 'mainloop-' + suite; directory = ROOT / 'data/tests' / name
        report = json.loads((directory / 'report.json').read_text()); assert report['passed']
        for p, h in report['sources'].items(): assert sha256((ROOT / p).read_bytes()).hexdigest() == h, p
        hashes[name] = sha256((directory / 'report.json').read_bytes()).hexdigest()
        elf = directory / (name + '.elf')
        assert sha256(elf.read_bytes()).hexdigest() == report['fixture_elf_sha256']
        symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
            [args.avr_prefix + 'nm', '-n', str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
        inputs = [v for v in rows if family(v) == suite]
        with WorkEmulator(args.emulator, elf.with_suffix('.uze'), directory / 'benchmark') as emu:
            def stop(symbol): emu.command(f'RUN_TO {symbols[symbol]//2}'); emu.wait()
            stop('main'); emu.command('SD_RESET'); stop('call_ready')
            for index, (label, kind, actor, argument, before, video, pads, seed) in enumerate(inputs):
                cpus = []
                def measured(**kwargs):
                    cpu = MPU(**kwargs); cpus.append(cpu); return cpu
                spec = FUNCTIONS[kind]
                after, expected_video, waits, samples, value, delays, io, work = reference(
                    measured, rom, spec, actor, argument, before, video, pads, apu_seed=seed, extra_waits=(0xdd7e,))
                if index: stop('call_run')
                write_memory(emu, 'SPIRAM', 0x10000, before)
                write_memory(emu, 'SPIRAM', 0x15000, video)
                write_memory(emu, 'SRAM', symbols['action_apu_seed'] & 4095, bytes([seed, 0, 0]))
                write_memory(emu, 'SRAM', symbols['work_cycles'] & 4095, bytes(92))
                io_guard = bytes((i*29+17) & 255 for i in range(3072))
                write_memory(emu, 'SPIRAM', 0x1a400, io_guard)
                assert len(pads) <= 0x2400
                streams = len(pads)//3 if len(pads) > 3 else 0
                write_memory(emu, 'SRAM', symbols['call_stream_len'] & 4095, struct.pack('<H', streams))
                if streams:
                    write_memory(emu, 'SPIRAM', 0x18000, pads)
                packet = struct.pack('<HBBBB', symbols[spec[1]]//2, actor, argument, 0, 0) + pads[:3]
                write_memory(emu, 'SRAM', symbols['call_target'] & 4095, packet)
                stop(spec[1]); begin = emu.command('READ_REGS')
                emu.command('STEP_OUT'); emu.wait(); end = emu.command('READ_REGS')
                stop('call_done')
                assert emu.memory('SRAM', symbols['call_status'] & 4095, 1) == b'\0', label
                actual = emu.memory('SPIRAM', 0x10000, 2048)
                assert actual[:0x160]+actual[0x200:] == after[:0x160]+after[0x200:], label
                assert emu.memory('SPIRAM', 0x15000, 2084) == expected_video, label
                count = int.from_bytes(emu.memory('SRAM', symbols['action_io_count'] & 4095, 2), 'little')
                assert count == len(io), label
                trace = emu.memory('SPIRAM', 0x1a400, 3072)
                expected_io = bytes(b for event in io for b in event)
                assert trace[:count*4] == expected_io and trace[count*4:] == io_guard[count*4:], label
                assert emu.memory('SRAM', symbols['work_cycles'] & 4095, 92) == struct.pack('<III20I', *work[:3], *work[3]), label
                if value is not None:
                    assert emu.memory('SRAM', symbols['call_value'] & 4095, 1)[0] == value, label
                assert struct.unpack('<HH', emu.memory('SRAM', symbols['call_waits'] & 4095, 4)) == (waits, samples), label
                cycles = end['cycle'] - begin['cycle']
                results.append({'fixture': label, 'function': spec[1], 'native_avr_cycles': cycles,
                    'original_body_cycles': cpus[0].processorCycles,
                    'original_injected_video_cycles': sum(c.processorCycles for c in cpus[1:]),
                    'video_callbacks': waits, 'pad_samples': samples, 'source_io_events': len(io),
                    'apu_status_input': seed, 'work_cycles': work[0], 'work_instruction_callbacks': work[1],
                    'work_digest': work[2], 'fade_short': delays[0], 'fade_long': delays[1],
                    'fade_source_cycles': delays[2]})
                print(spec[1], label, cycles, 'AVR cycles', flush=True)
    write_if_changed(ROOT / 'data/tests/mainloop-benchmark.json', json.dumps({
        'passed': True, 'scope': __doc__, 'rom_sha256': rom.digest, 'oracle_report_sha256': hashes,
        'checker_sha256': sha256(Path(__file__).read_bytes()).hexdigest(), 'results': results}, indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator', required=True); p.add_argument('--py65-path')
    p.add_argument('--avr-prefix', default='avr-')
    main(p.parse_args())
