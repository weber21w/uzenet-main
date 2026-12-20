#!/usr/bin/env python3
"""Require UART selection to change only registers and startup pin constants."""
import argparse
import hashlib
import json
import subprocess
import tempfile
from pathlib import Path
from check_fast_rx import load
from uart_model import uart_registers


def binary(path):
    with tempfile.TemporaryDirectory() as directory:
        output = Path(directory) / 'boot.bin'
        subprocess.run(['avr-objcopy', '-O', 'binary', '-j', '.text', '-j', '.tile',
                        '-j', '.prog', '--set-section-flags', '.tile=alloc,load',
                        '--set-section-flags', '.prog=alloc,load,code',
                        str(path), str(output)], check=True)
        return output.read_bytes()


def check(uart0, uart1):
    s0, o0 = load(uart0)
    s1, o1 = load(uart1)
    assert uart_registers(s0).port == 0 and uart_registers(s1).port == 1
    assert o0.keys() == o1.keys(), 'instruction locations changed'
    for name in ('io_table', 'io_table_end', 'Prog_Sector', 'Prog_Page'):
        assert s0[name] == s1[name], (name, 'moved')
    a, b = binary(uart0), binary(uart1)
    assert len(a) == len(b) == 4096
    expected = bytearray(b)
    origin = 0xf000
    # LDS/STS have the identical opcode, size and cycles on both USARTs.
    instructions = 0
    for pc, (size, op, args, _) in o1.items():
        if op not in ('lds', 'sts'):
            continue
        addr = int(args[1 if op == 'lds' else 0], 0)
        if 0xc8 <= addr <= 0xce:
            assert size == 4
            expected[pc-origin+2:pc-origin+4] = (addr-8).to_bytes(2, 'little')
            instructions += 1
    table_changes = 0
    for offset in range(s1['io_table']-origin, s1['io_table_end']-origin, 2):
        addr, value = b[offset:offset+2]
        if 0xc8 <= addr <= 0xce:
            expected[offset] = addr-8
            table_changes += 1
        elif addr in (0x2a, 0x2b, 0x22):
            old, new = {0x2a: (0xda, 0xd2), 0x2b: (0x7d, 0x77),
                        0x22: (0xfb, 0x7b)}[addr]
            assert value == old
            expected[offset+1] = new
            table_changes += 1
    assert instructions and table_changes == 8
    assert a == expected, ('unexpected loadable-byte differences',
        [hex(origin+i) for i, (v, w) in enumerate(zip(a, expected)) if v != w][:16])
    return dict(uart0_sha256=hashlib.sha256(a).hexdigest(),
                uart1_sha256=hashlib.sha256(b).hexdigest(),
                remapped_instructions=instructions, startup_table_changes=table_changes,
                added_flash_bytes=0, instruction_cycle_changes=0)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('uart0'); parser.add_argument('uart1'); parser.add_argument('--report')
    args = parser.parse_args()
    report = check(args.uart0, args.uart1)
    print(json.dumps(report, indent=2))
    if args.report:
        Path(args.report).write_text(json.dumps(report, indent=2)+'\n')
