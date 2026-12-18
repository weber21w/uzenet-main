#!/usr/bin/env python3
"""Measure original F11D busy-loop body without NMI for future source scheduling.

This is source analysis, not a native implementation or elapsed-time model.
"""
import argparse
from hashlib import sha256
import inspect
import json
from pathlib import Path
import sys
from rom import ROOT, Rom, source_rom, write_if_changed


def main(args):
    if args.py65_path: sys.path.insert(0, str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom = Rom.read(source_rom())
    ram = [0] * 65536; ram[0x8000:] = rom.prg
    cpu = MPU(memory=ram); cpu.pc = 0xf11d; cpu.sp = 0xfd
    ram[0x1fe:0x200] = [0xff, 0x6f]
    instructions = 0
    while cpu.pc != 0x7000:
        cpu.step(); instructions += 1
        assert instructions < 2000000
    assert cpu.processorCycles == 5033815 and instructions == 1374488
    assert ram[0x8c:0x8f] == [0, 0, 0]
    report = {'passed': True, 'scope': __doc__, 'rom_sha256': rom.digest,
        'checker_sha256': sha256(Path(__file__).read_bytes()).hexdigest(),
        'reference_cpu_sha256': sha256(Path(inspect.getfile(MPU)).read_bytes()).hexdigest(),
        'entry': 'F11D', 'return_sentinel': '7000', 'source_body_cycles_including_rts': cpu.processorCycles,
        'source_instructions': instructions, 'scratch_after': {f'{p:04X}': ram[p] for p in (0x8c, 0x8d, 0x8e)},
        'source_range': {'start': 0xf11d, 'end_exclusive': 0xf13c,
                         'sha256': sha256(rom.prg[0x711d:0x713c]).hexdigest()},
        'nested_count': {'outer': 7, 'middle': 255, 'inner': 255},
        'integration': 'Native EFE6..F13B now calls an explicit per-instruction source-time boundary. '
                       'Production NMI/audio progression during F11D remains unimplemented.'}
    write_if_changed(ROOT/'data/analysis/time-expiry-delay.json', json.dumps(report, indent=2)+'\n')
    print(f'PASS: original F11D body {cpu.processorCycles} cycles, {instructions} instructions, no NMI')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('--py65-path')
    main(p.parse_args())
