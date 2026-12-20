#!/usr/bin/env python3
"""Check original complete ending/control continuations and delayed button polls.

Input schedules are derived from original 6502 poll counts, never native code.
These are video-only original/native comparisons, not full NMI timing.
"""
import argparse
from pathlib import Path
import sys
from check_ending import FUNCTIONS, SOURCES
import ending_oracle as oracle
from ending_oracle import reference, run
from ending_vectors import cases
from rom import Rom, source_rom


def main(args):
    if args.py65_path:
        sys.path.insert(0, str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom = Rom.read(source_rom())
    base = cases(rom)[0]
    rows = []
    thresholds = {}
    poll_counts = []
    for label, kind, upper, lower in (
        ('winner-upper', 33, 0x88, 0x80),
        ('winner-lower', 33, 0x80, 0x88),
        ('winner-both-upper-precedence', 33, 0x88, 0x88),
        ('direct-ending-lower', 35, 0x80, 0x88),
    ):
        before = bytearray(base[4])
        before[0x1d], before[0x3d], before[0xe2] = upper, lower, 0
        before = bytes(before)
        baseline = reference(MPU, rom, FUNCTIONS[kind], 0, 0, before, base[5],
                             bytes([16, 0, 0]), extra_waits=(0xdd7e,))
        samples = baseline[3]
        assert samples > 0 and baseline[4] == 1
        assert samples + 2 < 65536, (label, samples)
        thresholds[(FUNCTIONS[kind][0], before)] = samples + 1
        poll_counts.append(samples + 1)
        rows.append((label, kind, len(rows), 0, before, base[5], bytes(3), 0))
        print(label, 'original baseline samples', samples, flush=True)

    # Keep long identical prefixes compact. Only the external pad device is
    # scheduled here; every original game instruction still executes in py65.
    def delayed_reference(factory, rom, spec, actor, argument, before, video, pads, **kwargs):
        threshold = thresholds[(spec[0], before)]
        class ScheduledMPU(factory):
            def __init__(self, **options):
                super().__init__(**options)
                self.pad_polls = 0
            def step(self):
                if self.pc == 0x80a6:
                    self.pad_polls += 1
                    self.memory.pads = bytes([0, 16 if self.pad_polls > threshold else 0, 0])
                return super().step()
        result = reference(ScheduledMPU, rom, spec, actor, argument, before, video, pads, **kwargs)
        assert result[3] == threshold + 1 and result[4] == 1
        return result
    oracle.reference = delayed_reference
    args.extra_waits = (0xdd7e,)
    run(args, 'ending-control-flow', tuple('tests/ending_control_flow_fixture.S' if p == 'tests/ending_fixture.S' else p for p in SOURCES), FUNCTIONS, rows,
        ('tools/check_ending_control_flow.py', 'tools/check_ending.py',
         'tools/ending_vectors.py', 'tools/ending_assets.py',
         'tests/menu_call_fixture.S', 'tests/ending_io_fixture.S', 'tests/ending_fixture.S'),
        extra_flags=('-DSPY_WRAP_GFX=1', '-Wl,--wrap=spy_gfx_service_8f37',
                     '-Wl,--wrap=spy_gfx_sample',
                     *(f'-DSPY_DELAY_{i}={n}' for i,n in enumerate(poll_counts))))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator', required=True)
    parser.add_argument('--kernel', required=True)
    parser.add_argument('--packrom', required=True)
    parser.add_argument('--py65-path')
    parser.add_argument('--avr-prefix', default='avr-')
    parser.add_argument('--limit', type=int)
    parser.add_argument('--match')
    main(parser.parse_args())
