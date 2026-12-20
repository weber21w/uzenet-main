#!/usr/bin/env python3
"""Compare simultaneous upper/lower action starts and shared sound scratch order.

Every legal pair is tested with supplied idle/busy APUSTATUS values. Full NMI,
APU length counters and waveform synthesis are outside this routine contract.
"""
import argparse
from pathlib import Path
import sys
from action_oracle import run
from action_vectors import cases
from check_action_engine import FUNCTIONS, SOURCES
from rom import Rom, source_rom


def main(args):
    if args.py65_path: sys.path.insert(0, str(Path(args.py65_path).resolve()))
    base = cases(Rom.read(source_rom()))[0]
    rows = []
    for upper in range(1, 28):
        for lower in range(1, 28):
            for seed in (0, 10):
                before = bytearray(base[4]); before[0x37] = upper; before[0x57] = lower
                rows.append((f'pair-{upper}-{lower}-{seed}', 0, 0, 0,
                             bytes(before), base[5], base[6], seed))
    run(args, 'action-engine-pairs', SOURCES, FUNCTIONS, rows,
        ('tools/check_action_engine.py', 'tools/check_action_pairs.py', 'tools/action_vectors.py',
         'tools/action_assets.py', 'tests/menu_call_fixture.S', 'tests/action_io_fixture.S'))


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator', required=True); p.add_argument('--kernel', required=True)
    p.add_argument('--packrom', required=True); p.add_argument('--py65-path')
    p.add_argument('--avr-prefix', default='avr-'); p.add_argument('--limit', type=int)
    p.add_argument('--match')
    main(p.parse_args())
