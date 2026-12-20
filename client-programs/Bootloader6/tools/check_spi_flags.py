#!/usr/bin/env python3
"""Exercise sticky SPIF and the linked direct-write/readback handoff.

ATmega644 data sheet 2593O, section 16.5.2:
https://ww1.microchip.com/downloads/en/DeviceDoc/doc2593.pdf
The model rejects premature data reads/collisions; it does not simulate their
corrupted wire data. --before is a negative control without the handoff fix.
"""
import argparse
import json
from pathlib import Path
from check_fast_rx import CPU, load
from check_grant_rx import run_case


def flags(program):
    c = CPU(program)
    assert c.read(0x4d) == 1  # No transfer has completed since reset.
    c.write(0x4e, 0x55)
    assert c.read(0x4d) == 1  # Reading before completion does not arm SPIF clear.
    c.cycles = 16
    c.read(0x4e)
    assert c.spi_flags == 0x80
    c.write(0x4e, 0xaa)
    assert c.read(0x4d) == 0x81  # A new transfer does not clear old SPIF.
    c.cycles = 32
    c.read(0x4e)
    assert c.read(0x4d) == 1  # Status, then data READ, clears SPIF.
    c.write(0x4e, 0)
    c.cycles = 48
    assert c.read(0x4d) == 0x81
    c.write(0x4e, 3)
    assert c.read(0x4d) == 1  # Status, then data WRITE, also clears SPIF.
    c.cycles = 1000
    assert c.read(0x4d) == 0x81  # Completion survives unrelated elapsed time.
    c.read(0x4e)
    assert c.read(0x4d) == 1


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('elf')
    p.add_argument('--before')
    p.add_argument('--report')
    a = p.parse_args()
    program = load(Path(a.elf))
    flags(program)
    negative = []
    if a.before:
        old = load(Path(a.before))
        for size in (1, 4, 257):
            try:
                run_case(old, size, 78, 0, 252)
            except AssertionError as e:
                assert str(e) == 'SPI result read before completion', str(e)
                negative.append(dict(size=size, error=str(e)))
            else:
                raise AssertionError('old firmware unexpectedly passed')
    positive = [run_case(program, size, 78, phase, line, width)
                for size in (1, 4, 257)
                for phase, line, width in ((0, 252, 0), (1819, 25, 128))]
    result = dict(passed=True, sticky_flag_semantics=True,
                  negative_controls=negative, fixed_cases=positive)
    if a.report:
        Path(a.report).write_text(json.dumps(result, indent=2) + '\n')
    print('PASS: sticky SPIF read/write clearing and linked payload handoff')


if __name__ == '__main__':
    main()
