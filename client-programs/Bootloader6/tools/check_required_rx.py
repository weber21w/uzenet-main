#!/usr/bin/env python3
"""Linked required-byte receive: timeout/error gating and caller-stack balance."""
import sys
from check_fast_rx import CPU, load


def exercise(program, entry, byte, errors, timeout_seed=1):
    cpu = CPU(program)
    cpu.r = [(index * 19 + 7) & 255 for index in range(32)]
    cpu.r[1] = 0
    before = cpu.r[:]
    cpu.tflag = cpu.irq = True
    # Exercise the real ring consumer in all profiles. Timed loading/IRQ
    # ownership is separately covered by check_grant_rx/check_fast_frames.
    cpu.mem[0x3e] = 0
    cpu.put('uart_rx_head', int(byte is not None))
    cpu.put('uart_rx_tail', 0)
    cpu.put('uart_rx_errors', errors)
    cpu.mem[cpu.address('uart_rx_buf')] = byte or 0
    continuation = program[0]['upload_command']
    guard = [0xA5, 0x5A, 0x13, 0xC7]
    cpu.stack = guard + [continuation >> 8, continuation & 255]
    first = True
    polls = 0

    def hook(c):
        nonlocal first, polls
        if c.pc == program[0]['upload_wait_loop']:
            if first:
                assert [c.r[i] for i in (18, 19, 21)] == [0, 0, 16]
                # Shorten the wait only after verifying the production limit.
                if byte is None:
                    c.r[18], c.r[19], c.r[21] = [(timeout_seed >> shift) & 255 for shift in (0, 8, 16)]
                first = False
            polls += 1
        return False

    cpu.hook = hook
    required = entry == 'upload_wait'
    failed = required and (byte is None or errors != 0)
    cpu.run(entry, stop='upload_failed' if failed else 'upload_command')
    assert cpu.stack == guard, (entry, byte, errors, 'caller stack changed')
    assert cpu.tflag and cpu.irq, 'receive changed T/IRQ'
    assert all(cpu.r[i] == before[i] for i in (*range(1, 18), 20, 22, 23, 26, 27, 28, 29))
    assert cpu.read(cpu.address('uart_rx_errors')) == errors
    assert not cpu.spi, 'byte reception touched SPI'
    if byte is None:
        assert polls == timeout_seed and not cpu.carry
    else:
        assert polls == 1 and cpu.r[24] == byte and cpu.carry
    return int(failed)


for elf in sys.argv[1:]:
    program = load(elf)
    cases = 0
    for entry in ('upload_wait', 'upload_wait_raw'):
        for byte in range(256):
            for errors in (0, 1, 4, 8, 16, 28, 255):
                exercise(program, entry, byte, errors)
                cases += 1
        for seed in (1, 256, 65536):
            for errors in (0, 28):
                exercise(program, entry, None, errors, seed)
                cases += 1
    print(f'Required RX OK: {cases} cases; every byte, sticky errors, raw drain, timeout borrows, preserved caller stack/registers/T/IRQ ({elf})')
